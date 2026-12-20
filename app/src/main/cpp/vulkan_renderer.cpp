#include "vulkan_renderer.h"
#include "math3d.h"
#include "effects.h"

#include <android/log.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "AmazingVK", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "AmazingVK", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "AmazingVK", __VA_ARGS__)

namespace amazing {

namespace {

constexpr int kUboSlots = 12;
constexpr int kMaxViews = 6;
constexpr int kMaxMeshInstances = 9000;
constexpr int kMaxSplats = 6000;
constexpr int kMaxRibbonVerts = 4096;
constexpr int kMaxLineVerts = 30000;
constexpr int kPostSlotCube = 8;
constexpr int kPostSlotFlat = 9;
constexpr float kNear = 0.05f;
constexpr float kFar = 100.0f;
constexpr float kFlatFovY = 64.0f * kPi / 180.0f;
constexpr float kVrFovY = 84.0f * kPi / 180.0f;
constexpr float kIpd = 0.064f;       // stereo camera eye separation (metres)
constexpr float kLensIpd = 0.062f;   // nominal viewer lens separation for display alignment
constexpr float kStageDepth = 2.65f;
constexpr int kNumPalettes = 12;
constexpr int kMenuW = 800, kMenuH = 720; // Android-painted 3D menu texture size
constexpr float kMenuFill = 0.90f;        // fraction of the vertical frustum filled at its distance
constexpr float kMenuDistance = 2.20f;

enum ParamIndex {
    P_TIME_DILATION = 0,
    P_MOTION_GAIN = 1,
    P_BLOOM = 2,
    P_BLOOM_THRESHOLD = 3,
    P_EXPOSURE = 4,
    P_MIRROR_ON = 5,
    P_DEPTH_ON = 6,
    P_LUT_ON = 7,
    P_FADER = 8,
    P_AUTO_PALETTE = 9,
    P_SENSORS_ON = 10,
    P_LENS_K = 11,
    P_LUT_SELECT = 12,
    P_MIRROR_X = 13,
    P_MIRROR_Y = 14,
    P_FADER_WHITE = 15,
    P_COUNT = 16
};

enum PipeId {
    PIPE_SKY = 0, PIPE_STAGE_UNUSED, PIPE_MESH, PIPE_RIBBON, PIPE_SPRITE, PIPE_GLOWLINE,
    PIPE_SPLAT, PIPE_BRIGHT, PIPE_BLUR, PIPE_POST_FLAT, PIPE_POST_CUBE,
    PIPE_STAGE_FIRST, // + (effect - 5) for effects 5..16
    PIPE_COUNT = PIPE_STAGE_FIRST + 12
};

struct alignas(16) Ubo {
    Mat4 viewProj;
    Mat4 view;
    Vec4 camRight;     // xyz = right, w = sim time
    Vec4 camUp;        // xyz = up, w = view aspect
    Vec4 camFwd;       // xyz = forward, w = tan(fovY/2)
    Vec4 camPos;       // xyz = position, w = real time
    Vec4 resolution;   // x = width, y = height, z = aspect, w = output mode
    Vec4 palette[5];
    Vec4 signals;      // A, A1, A2, A3
    Vec4 signals2;     // MOD, MOD1, MOD2, MOD3
    Vec4 motion;       // gyro, lin accel, V, touch
    Vec4 pointer;      // x, y, dx, dy
    Vec4 energies;     // heat, mass, flow, light
    Vec4 fx;           // effect, fxTime, beat pulse, time dilation
    Vec4 fx2;          // viewIndex, viewAspect, eye, variant
    Vec4 style;        // style, focus, extra x, extra y
    Vec4 misc;         // palette blend, motion gain, sensors on, unused
    Vec4 menuCenterW;  // xyz = world-space menu panel centre, w = half width
    Vec4 menuRight;    // xyz = menu right axis, w = half height
    Vec4 menuUp;       // xyz = menu up axis, w = visible flag
    Vec4 menuNormal;   // xyz = panel normal pointing at the viewer, w = opacity
    Vec4 menuMisc;     // x = projection aspect, y = tan(fovY/2), z = unused, w = VR eye optical-centre shift
    Vec4 audio;        // x = bass, y = mid, z = high, w = level (curved)
    Vec4 audio2;       // x = audio beat, y = live audio active, z,w = unused
};
static_assert(sizeof(Ubo) == 544, "UBO layout must match shaders/common.glsl");

struct alignas(16) SharedState {
    int effect = 0;
    int outputMode = kOutputFlat;
    int paletteIndex = 0;
    float palette[5][4]{};
    float palFrom[5][4]{};
    float palTo[5][4]{};
    float paletteBlend = 1.0f;
    int paletteTarget = 0;
    int lastAutoBeat = -1000;
    bool paletteAuto = true;

    float timeDilation = 1.0f, motionGain = 1.0f;
    float bloom = 0.72f, bloomThreshold = 1.0f, exposure = 0.0f;
    float mirrorOpacity = 0.0f, depthOpacity = 0.0f, lutAlpha = 0.0f, faderAlpha = 0.0f;
    float lensK = 0.17f, mirrorX = 2.0f, mirrorY = 2.0f, lutSelect = 0.0f, faderWhite = 0.0f;
    bool autoPalette = true, sensorsOn = true;

    double simTime = 0.0, realTime = 0.0;
    float simT = 0.0f, realT = 0.0f;
    float beatPhase = 0.0f, beatPulse = 0.5f;
    float signals[4]{0.4f, 0.5f, 0.4f, 0.4f};
    float signals2[4]{0.5f, 0.5f, 0.5f, 0.5f};
    float energies[4]{0.22f, 0.22f, 0.45f, 0.25f};
    float V = 0.0f;
    // Live microphone / music-file analysis (level, bass, mid, treble, beat pulse).
    bool audioOn = false;
    float audioLevel = 0.0f, audioBass = 0.0f, audioMid = 0.0f, audioTreble = 0.0f, audioBeat = 0.0f;
    float gyroMag = 0.0f, linAcc = 0.0f;
    float gyroMagSm = 0.0f, linAccSm = 0.0f;
    float ptrX = 0.5f, ptrY = 0.5f, dragDX = 0.0f, dragDY = 0.0f;
    bool touchDown = false;
    float touchSm = 0.0f;
    CameraBasis baseCam; // after sensor smoothing + touch offsets

    // pointer/reversal helpers
    float prevGyro[3]{0, 0, 0}, prevLin[3]{0, 0, 0};
    bool havePrevMotion = false;
    float reversal = 0.0f;
    float gyroJerk = 0.0f;
    float prevGyroMag = 0.0f;
    bool haveSensor = false;
    CameraBasis targetBasis, smoothBasis;
    Vec3 alignRight{1.0f, 0.0f, 0.0f}, alignUp{0.0f, 1.0f, 0.0f}, alignFwd{0.0f, 0.0f, -1.0f};
    double lastSensorTime = 0.0;
    double lastPtrEventTime = 0.0;
    float yawOffset = 0.0f, pitchOffset = 0.0f;

    // World-space 3D menu panel (anchored to the camera pose when opened/recentred).
    bool menuVisible = false;
    int menuAnchoredMode = -1;
    Vec3 menuCenter{0.0f, 0.0f, -2.2f};
    Vec3 menuRight{1.0f, 0.0f, 0.0f}, menuUp{0.0f, 1.0f, 0.0f}, menuNormal{0.0f, 0.0f, 1.0f};
    float menuHalfW = 1.7f, menuHalfH = 1.53f;
};

struct Vertex {
    float pos[3];
    float nrm[3];
    float uv[2];
};
struct MeshInstance {
    float model[16];
    float color[4];
    float params[4];
};
static_assert(sizeof(MeshInstance) == 96, "MeshInstance must be 96 bytes");
struct RibbonVertex { float pos[3]; float uv[2]; };
struct LineVertex { float pos[3]; float color[4]; float uv[2]; };
struct SplatInstance { float pos[4]; float color[4]; float axisU[4]; float axisV[4]; };
static_assert(sizeof(SplatInstance) == 64, "SplatInstance must be 64 bytes");

struct PointerEvent { float x, y, dx, dy; int action; };

struct Img {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    uint32_t w = 0, h = 0, layers = 1;
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
};

struct PC4 { float x, y, z, w; };

// 12 Color Stories, each 5 linear-ish HDR colours. Row = palette, column = colour stop.
const float kPalettes[kNumPalettes][5][4] = {
    {{0.030f, 0.480f, 0.560f, 1}, {0.050f, 0.760f, 0.860f, 1}, {0.930f, 0.120f, 0.520f, 1}, {1.000f, 0.550f, 0.110f, 1}, {1.000f, 0.860f, 0.600f, 1}}, // Solar Lotus
    {{0.015f, 0.040f, 0.160f, 1}, {0.030f, 0.560f, 0.500f, 1}, {0.080f, 0.830f, 0.400f, 1}, {0.460f, 0.200f, 0.950f, 1}, {0.920f, 0.900f, 0.600f, 1}}, // Deep Aurora
    {{0.140f, 0.080f, 0.450f, 1}, {1.000f, 0.260f, 0.290f, 1}, {1.000f, 0.520f, 0.330f, 1}, {0.940f, 0.140f, 0.580f, 1}, {1.000f, 0.850f, 0.760f, 1}}, // Coral Garden
    {{0.010f, 0.060f, 0.250f, 1}, {0.040f, 0.360f, 0.940f, 1}, {0.040f, 0.800f, 0.840f, 1}, {0.950f, 0.300f, 0.400f, 1}, {0.880f, 0.950f, 1.000f, 1}}, // Oceanic Portal
    {{0.180f, 0.050f, 0.550f, 1}, {0.700f, 0.150f, 0.940f, 1}, {1.000f, 0.500f, 0.110f, 1}, {0.070f, 0.760f, 0.920f, 1}, {1.000f, 0.880f, 0.720f, 1}}, // Violet Halo
    {{0.350f, 0.020f, 0.120f, 1}, {0.950f, 0.090f, 0.070f, 1}, {1.000f, 0.400f, 0.045f, 1}, {1.000f, 0.700f, 0.140f, 1}, {1.000f, 0.900f, 0.700f, 1}}, // Fire Alchemy
    {{0.015f, 0.100f, 0.090f, 1}, {0.050f, 0.520f, 0.270f, 1}, {0.330f, 0.830f, 0.210f, 1}, {1.000f, 0.640f, 0.170f, 1}, {0.940f, 0.940f, 0.740f, 1}}, // Emerald Canopy
    {{0.020f, 0.030f, 0.160f, 1}, {0.070f, 0.150f, 0.720f, 1}, {0.050f, 0.700f, 0.850f, 1}, {1.000f, 0.540f, 0.100f, 1}, {1.000f, 0.920f, 0.760f, 1}}, // Jewel Dream
    {{0.180f, 0.030f, 0.260f, 1}, {0.850f, 0.140f, 0.440f, 1}, {1.000f, 0.430f, 0.700f, 1}, {1.000f, 0.660f, 0.210f, 1}, {0.850f, 0.700f, 1.000f, 1}}, // Rose Nebula
    {{0.050f, 0.150f, 0.950f, 1}, {0.050f, 0.780f, 1.000f, 1}, {0.100f, 0.880f, 0.340f, 1}, {1.000f, 0.830f, 0.100f, 1}, {1.000f, 0.150f, 0.440f, 1}}, // Electric Prism
    {{0.120f, 0.040f, 0.260f, 1}, {0.880f, 0.330f, 0.640f, 1}, {1.000f, 0.630f, 0.600f, 1}, {1.000f, 0.770f, 0.340f, 1}, {1.000f, 0.900f, 0.880f, 1}}, // Sakura Dusk
    {{0.010f, 0.050f, 0.160f, 1}, {0.040f, 0.680f, 0.760f, 1}, {0.140f, 0.930f, 0.760f, 1}, {1.000f, 0.280f, 0.600f, 1}, {1.000f, 0.840f, 0.680f, 1}}, // Cyan Bloom
};

inline Mat4 composePetalModel(const Vec3& center, float az, float r0, float tilt, float cant, float twist,
                              float len, float wide) {
    return mat4Translate(center) * mat4RotZ(az - kPi * 0.5f) * mat4Translate({0.0f, r0, 0.0f})
         * mat4RotX(tilt) * mat4RotY(cant) * mat4RotZ(twist) * mat4Scale({len * wide, len, len * 1.2f});
}

inline Mat4 composeCrystalModel(const Vec3& pos, float rx, float ry, float rz, float sx, float sy, float sz) {
    return mat4Translate(pos) * mat4RotZ(rz) * mat4RotY(ry) * mat4RotX(rx) * mat4Scale({sx, sy, sz});
}

inline Vec3 rotateAxis(const Vec3& v, const Vec3& axis, float angle) {
    float c = std::cos(angle), s = std::sin(angle);
    return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1.0f - c));
}

void buildPetalMesh(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, uint32_t& offset, uint32_t& indexOffset) {
    offset = static_cast<uint32_t>(verts.size());
    indexOffset = static_cast<uint32_t>(indices.size());
    constexpr int NY = 8, NX = 4;
    for (int iy = 0; iy <= NY; ++iy) {
        float t = static_cast<float>(iy) / NY;
        float shape = std::pow(std::sin(kPi * std::pow(std::max(t, 1e-4f), 0.78f)), 0.90f) * (1.0f - 0.22f * t);
        float halfW = 0.43f * shape + 0.004f;
        for (int ix = 0; ix <= NX; ++ix) {
            float s = static_cast<float>(ix) / NX * 2.0f - 1.0f;
            float x = s * halfW;
            float y = t;
            float z = 0.20f * (1.0f - s * s) * std::pow(std::max(0.0f, std::sin(kPi * t)), 0.8f) + 0.14f * t * t;
            Vertex v{};
            v.pos[0] = x; v.pos[1] = y; v.pos[2] = z;
            v.uv[0] = static_cast<float>(ix) / NX;
            v.uv[1] = t;
            verts.push_back(v);
        }
    }
    for (int iy = 0; iy < NY; ++iy) {
        for (int ix = 0; ix < NX; ++ix) {
            uint32_t a = offset + iy * (NX + 1) + ix;
            uint32_t b = a + 1;
            uint32_t c = a + (NX + 1);
            uint32_t d = c + 1;
            indices.push_back(a); indices.push_back(c); indices.push_back(b);
            indices.push_back(b); indices.push_back(c); indices.push_back(d);
        }
    }
    // Smooth normals from accumulated face normals.
    uint32_t count = static_cast<uint32_t>(verts.size()) - offset;
    std::vector<Vec3> accum(count, Vec3(0, 0, 0));
    for (size_t i = indexOffset; i < indices.size(); i += 3) {
        uint32_t ia = indices[i] - offset, ib = indices[i + 1] - offset, ic = indices[i + 2] - offset;
        Vec3 pa(verts[offset + ia].pos[0], verts[offset + ia].pos[1], verts[offset + ia].pos[2]);
        Vec3 pb(verts[offset + ib].pos[0], verts[offset + ib].pos[1], verts[offset + ib].pos[2]);
        Vec3 pc(verts[offset + ic].pos[0], verts[offset + ic].pos[1], verts[offset + ic].pos[2]);
        Vec3 n = cross(pb - pa, pc - pa);
        accum[ia] += n; accum[ib] += n; accum[ic] += n;
    }
    for (uint32_t i = 0; i < count; ++i) {
        Vec3 n = normalize(accum[i]);
        // petal mesh faces +Z; make normals front-facing (+Z)
        if (n.z < 0.0f) n = -n;
        verts[offset + i].nrm[0] = n.x; verts[offset + i].nrm[1] = n.y; verts[offset + i].nrm[2] = n.z;
    }
}

void buildCrystalMesh(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, uint32_t& offset, uint32_t& indexOffset) {
    offset = static_cast<uint32_t>(verts.size());
    indexOffset = static_cast<uint32_t>(indices.size());
    Vec3 top(0, 1.25f, 0), bot(0, -0.45f, 0);
    Vec3 ring[4] = {Vec3(0.45f, 0.15f, 0), Vec3(0, 0.15f, 0.45f), Vec3(-0.45f, 0.15f, 0), Vec3(0, 0.15f, -0.45f)};
    auto addTri = [&](Vec3 a, Vec3 b, Vec3 c) {
        Vec3 n = normalize(cross(b - a, c - a));
        uint32_t base = static_cast<uint32_t>(verts.size());
        Vec3 pts[3] = {a, b, c};
        const float uvs[3][2] = {{0.5f, 1.0f}, {0.0f, 0.3f}, {1.0f, 0.3f}};
        for (int k = 0; k < 3; ++k) {
            Vertex v{};
            v.pos[0] = pts[k].x; v.pos[1] = pts[k].y; v.pos[2] = pts[k].z;
            v.nrm[0] = n.x; v.nrm[1] = n.y; v.nrm[2] = n.z;
            v.uv[0] = uvs[k][0]; v.uv[1] = uvs[k][1];
            verts.push_back(v);
        }
        indices.push_back(base); indices.push_back(base + 1); indices.push_back(base + 2);
    };
    for (int i = 0; i < 4; ++i) {
        addTri(top, ring[i], ring[(i + 1) % 4]);
        addTri(bot, ring[(i + 1) % 4], ring[i]);
    }
}

} // namespace

// ===========================================================================
// VulkanRenderer::Impl
// ===========================================================================
struct VulkanRenderer::Impl {
    // ---- platform / handles
    ANativeWindow* window = nullptr;
    AAssetManager* assets = nullptr;
    std::string info;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;
    VkPhysicalDeviceMemoryProperties memProps{};
    VkPhysicalDeviceProperties devProps{};
    VkFormat swapFormat = VK_FORMAT_UNDEFINED;
    VkFormat hdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
    VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;
    VkImageAspectFlags depthAspect = VK_IMAGE_ASPECT_DEPTH_BIT;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkExtent2D extent{0, 0};
    std::vector<VkImage> swapImages;
    std::vector<VkImageView> swapViews;
    std::vector<VkFramebuffer> swapFBs;

    VkRenderPass rpScene = VK_NULL_HANDLE, rpSingle = VK_NULL_HANDLE, rpSwap = VK_NULL_HANDLE;
    VkCommandPool cmdPool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkSemaphore semAvail = VK_NULL_HANDLE, semDone = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;

    // ---- descriptors
    VkDescriptorSetLayout uboSetLayout = VK_NULL_HANDLE, texSetLayout = VK_NULL_HANDLE, postSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descPool = VK_NULL_HANDLE;
    VkDescriptorSet uboSets[kUboSlots]{};
    VkDescriptorSet texDummy = VK_NULL_HANDLE, texRd = VK_NULL_HANDLE, texTrail = VK_NULL_HANDLE;
    VkDescriptorSet texPattern[3]{};
    VkDescriptorSet texZome = VK_NULL_HANDLE;
    VkDescriptorSet postSetFlat = VK_NULL_HANDLE, postSetCube = VK_NULL_HANDLE;
    VkSampler sampRepeat = VK_NULL_HANDLE, sampClamp = VK_NULL_HANDLE, sampNearest = VK_NULL_HANDLE;

    // ---- pipelines
    VkPipeline pipelines[PIPE_COUNT]{};
    VkPipelineLayout pipeLayouts[PIPE_COUNT]{};

    // ---- UBO buffer
    VkBuffer uboBuffer = VK_NULL_HANDLE;
    VkDeviceMemory uboMemory = VK_NULL_HANDLE;
    uint8_t* uboMapped = nullptr;
    uint32_t uboStride = 448;

    // ---- geometry / buffers
    VkBuffer vertexBuf = VK_NULL_HANDLE, indexBuf = VK_NULL_HANDLE;
    VkDeviceMemory vertexMem = VK_NULL_HANDLE, indexMem = VK_NULL_HANDLE;
    uint32_t petalIndexOffset = 0, petalIndexCount = 0, crystalIndexOffset = 0, crystalIndexCount = 0;
    VkBuffer instanceBuf = VK_NULL_HANDLE;
    VkDeviceMemory instanceMem = VK_NULL_HANDLE;
    MeshInstance* instanceMapped = nullptr;
    uint32_t meshInstances = 0, petalInstances = 0, crystalInstances = 0;
    VkBuffer ribbonBuf = VK_NULL_HANDLE;
    VkDeviceMemory ribbonMem = VK_NULL_HANDLE;
    RibbonVertex* ribbonMapped = nullptr;
    uint32_t ribbonVertOffsets[3]{}, ribbonVertCounts[3]{};
    VkBuffer lineBuf = VK_NULL_HANDLE;
    VkDeviceMemory lineMem = VK_NULL_HANDLE;
    LineVertex* lineMapped = nullptr;
    uint32_t lineVertCount = 0, blossomVertOffset = 0, blossomVertCount = 0;
    VkBuffer splatBuf = VK_NULL_HANDLE;
    VkDeviceMemory splatMem = VK_NULL_HANDLE;
    SplatInstance* splatMapped = nullptr;
    uint32_t splatCounts[kMaxViews]{};
    VkBuffer simStaging[2]{};
    VkDeviceMemory simStagingMem[2]{};
    uint8_t* simStagingMapped[2]{};

    // ---- textures & render targets
    Img zomeImg, rdImg, trailImg, patternImg[3], dummyImg;
    Img menuImg;
    VkBuffer menuStaging = VK_NULL_HANDLE;
    VkDeviceMemory menuStagingMem = VK_NULL_HANDLE;
    uint8_t* menuStagingMapped = nullptr;
    Img cubeColor, cubeDepth;
    VkImageView cubeLayerViews[6]{};
    VkFramebuffer cubeFBs[6]{};

    int eyeW = 0, sceneH = 0, sceneTotalW = 0;
    bool sceneTargetsStereo = false;
    Img sceneColor, sceneDepth;
    VkFramebuffer sceneFB = VK_NULL_HANDLE;
    Img bloomImgs[6];
    VkFramebuffer bloomFBs[6]{};
    int bloomW[6]{}, bloomH[6]{};
    bool targetsValid = false;

    // ---- simulations & procedural content
    GrayScott rd;
    Physarum phy;
    SpaceTree tree;
    SplatRosette rosette;
    std::vector<SplatInstance> splatWorld;
    std::vector<SplatInstance> splatScratch;
    std::vector<uint32_t> splatOrder;
    std::vector<float> splatDepth;
    bool rdDirty = false, trailDirty = false;
    bool softwareGpu = false;
    int cubeSize = 192;
    uint32_t swapWantedW = 0, swapWantedH = 0;
    std::atomic<float> displayDpi{0.0f};

    // ---- state / threading
    SharedState st;
    std::array<std::atomic<float>, P_COUNT> params{};
    std::atomic<int> pendingEffect{0};
    std::atomic<int> pendingOutputMode{kOutputFlat};
    std::atomic<int> pendingPalette{-1};
    std::atomic<bool> paused{false};
    std::atomic<bool> running{false};
    std::atomic<uint32_t> pendingW{0}, pendingH{0};
    std::atomic<bool> resetViewRequested{false};
    std::atomic<bool> resetCameraRequested{false};
    bool pendingResize = false;
    bool forceRecreateScene = false;
    std::thread thread;

    std::mutex sensorMutex;
    float sensorRot[9]{1,0,0, 0,1,0, 0,0,1};
    float sensorGyro[3]{0,0,0}, sensorAccel[3]{0,9.81f,0}, sensorLinear[3]{0,0,0};
    uint32_t sensorSeq = 0;

    std::mutex inputMutex;
    std::deque<PointerEvent> pointerEvents;

    std::mutex audioMutex;
    float audioIn[5]{0, 0, 0, 0, 0}; // level, bass, mid, treble, beat
    double audioStamp = -1.0e9;      // steady_clock seconds of last real audio packet

    // ---- 3D world-space menu panel state
    struct MenuPickState {
        bool valid = false;
        bool vr = false;
        uint32_t swapW = 1, swapH = 1;
        int eyeW = 1, sceneH = 1;
        float lensK = 0.17f;
        Vec3 camRight{1, 0, 0}, camUp{0, 1, 0}, camFwd{0, 0, -1};
        Vec3 center{0, 0, -kMenuDistance}, right{1, 0, 0}, up{0, 1, 0}, normal{0, 0, 1};
        float halfW = 1.7f, halfH = 1.53f;
        float eyeShift = 0.0f;
    };
    std::mutex menuStateMutex;
    bool menuReqVisible = false, menuReqRecenter = false;
    float menuHitOut[4]{0, 0, 0, 0}; // x, y (800x720 UI), on-panel flag, unused
    MenuPickState menuPick;
    std::mutex menuTexMutex;
    std::vector<uint8_t> pendingMenuTex;
    bool pendingMenuTexFlag = false;

    std::mutex statsMutex;
    float statsOut[24]{};

    float fpsSm = 30.0f;
    float frameMsSm = 16.0f;
    double lastTime = 0.0;
    double lastPerfLog = 0.0;
    double perfClock = 0.0;

    // =======================================================================
    // Init / cleanup helpers
    // =======================================================================
    uint32_t findMemType(uint32_t typeBits, VkMemoryPropertyFlags want) {
        for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
            if ((typeBits & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & want) == want) return i;
        }
        return UINT32_MAX;
    }

    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags memFlags,
                      VkBuffer& outBuf, VkDeviceMemory& outMem, void** outMapped = nullptr) {
        VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        ci.size = size; ci.usage = usage; ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device, &ci, nullptr, &outBuf) != VK_SUCCESS) return false;
        VkMemoryRequirements req{};
        vkGetBufferMemoryRequirements(device, outBuf, &req);
        uint32_t mt = findMemType(req.memoryTypeBits, memFlags);
        if (mt == UINT32_MAX) return false;
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = req.size; ai.memoryTypeIndex = mt;
        if (vkAllocateMemory(device, &ai, nullptr, &outMem) != VK_SUCCESS) return false;
        vkBindBufferMemory(device, outBuf, outMem, 0);
        if (outMapped) {
            if (vkMapMemory(device, outMem, 0, size, 0, outMapped) != VK_SUCCESS) return false;
        }
        return true;
    }

    Img createImage2D(uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags usage, uint32_t layers = 1,
                      VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT,
                      VkImageLayout initialLayout = VK_IMAGE_LAYOUT_UNDEFINED) {
        Img out;
        out.w = w; out.h = h; out.layers = layers; out.fmt = fmt; out.layout = initialLayout;
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType = VK_IMAGE_TYPE_2D; ci.format = fmt;
        ci.extent = {w, h, 1}; ci.mipLevels = 1; ci.arrayLayers = layers;
        ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_OPTIMAL;
        ci.usage = usage; ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (vkCreateImage(device, &ci, nullptr, &out.image) != VK_SUCCESS) { LOGE("vkCreateImage failed fmt=%d", fmt); return out; }
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(device, out.image, &req);
        uint32_t mt = findMemType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (mt == UINT32_MAX) mt = findMemType(req.memoryTypeBits, 0);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = req.size; ai.memoryTypeIndex = mt;
        if (vkAllocateMemory(device, &ai, nullptr, &out.mem) != VK_SUCCESS) { LOGE("vkAllocateMemory(image) failed"); return out; }
        vkBindImageMemory(device, out.image, out.mem, 0);
        out.view = createImageView(out.image, fmt, viewType, aspect, 0, layers);
        return out;
    }

    VkImageView createImageView(VkImage image, VkFormat fmt, VkImageViewType type, VkImageAspectFlags aspect,
                                uint32_t baseLayer, uint32_t layerCount) {
        VkImageViewCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        ci.image = image; ci.viewType = type; ci.format = fmt;
        ci.subresourceRange = {aspect, 0, 1, baseLayer, layerCount};
        VkImageView view = VK_NULL_HANDLE;
        if (vkCreateImageView(device, &ci, nullptr, &view) != VK_SUCCESS) { LOGE("vkCreateImageView failed"); return VK_NULL_HANDLE; }
        return view;
    }

    void destroyImg(Img& img) {
        if (img.view) { vkDestroyImageView(device, img.view, nullptr); img.view = VK_NULL_HANDLE; }
        if (img.image) { vkDestroyImage(device, img.image, nullptr); img.image = VK_NULL_HANDLE; }
        if (img.mem) { vkFreeMemory(device, img.mem, nullptr); img.mem = VK_NULL_HANDLE; }
        img.w = img.h = 0; img.layers = 0;
    }

    VkCommandBuffer beginOneTime() {
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ai.commandPool = cmdPool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
        VkCommandBuffer cb = VK_NULL_HANDLE;
        vkAllocateCommandBuffers(device, &ai, &cb);
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(cb, &bi);
        return cb;
    }
    void endOneTime(VkCommandBuffer cb) {
        vkEndCommandBuffer(cb);
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1; si.pCommandBuffers = &cb;
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        vkFreeCommandBuffers(device, cmdPool, 1, &cb);
    }

    bool uploadImage(const Img& img, const void* data, size_t size, VkImageAspectFlags aspect, uint32_t layers, VkImageLayout finalLayout) {
        VkBuffer staging = VK_NULL_HANDLE; VkDeviceMemory stagingMem = VK_NULL_HANDLE; void* mapped = nullptr;
        if (!createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          staging, stagingMem, &mapped)) return false;
        std::memcpy(mapped, data, size);
        vkUnmapMemory(device, stagingMem);
        VkCommandBuffer cb = beginOneTime();
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = img.image; b.subresourceRange = {aspect, 0, 1, 0, layers};
        b.srcAccessMask = 0; b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
        VkBufferImageCopy region{};
        region.imageSubresource = {aspect, 0, 0, layers};
        region.imageExtent = {img.w, img.h, 1};
        vkCmdCopyBufferToImage(cb, staging, img.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = finalLayout;
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
        endOneTime(cb);
        vkDestroyBuffer(device, staging, nullptr);
        vkFreeMemory(device, stagingMem, nullptr);
        return true;
    }

    bool uploadDeviceBuffer(VkBuffer dst, const void* data, size_t size) {
        VkBuffer staging = VK_NULL_HANDLE; VkDeviceMemory stagingMem = VK_NULL_HANDLE; void* mapped = nullptr;
        if (!createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          staging, stagingMem, &mapped)) return false;
        std::memcpy(mapped, data, size);
        vkUnmapMemory(device, stagingMem);
        VkCommandBuffer cb = beginOneTime();
        VkBufferCopy region{0, 0, size};
        vkCmdCopyBuffer(cb, staging, dst, 1, &region);
        endOneTime(cb);
        vkDestroyBuffer(device, staging, nullptr);
        vkFreeMemory(device, stagingMem, nullptr);
        return true;
    }

    // =======================================================================
    // Device / swapchain / render passes
    // =======================================================================
    bool createVulkan(int width, int height) {
        pendingW = width; pendingH = height;
        VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        ai.pApplicationName = "Amazing"; ai.applicationVersion = 1;
        ai.pEngineName = "AmazingVK"; ai.apiVersion = VK_API_VERSION_1_1;
        const char* instExts[] = {"VK_KHR_surface", "VK_KHR_android_surface"};
        VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ici.pApplicationInfo = &ai; ici.enabledExtensionCount = 2; ici.ppEnabledExtensionNames = instExts;
        if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS) { LOGE("vkCreateInstance failed"); return false; }
        VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        sci.window = window;
        if (vkCreateAndroidSurfaceKHR(instance, &sci, nullptr, &surface) != VK_SUCCESS) { LOGE("vkCreateAndroidSurfaceKHR failed"); return false; }

        uint32_t gpuCount = 0; vkEnumeratePhysicalDevices(instance, &gpuCount, nullptr);
        if (gpuCount == 0) { LOGE("No Vulkan physical devices"); return false; }
        std::vector<VkPhysicalDevice> gpus(gpuCount);
        vkEnumeratePhysicalDevices(instance, &gpuCount, gpus.data());
        physical = gpus[0];
        for (auto g : gpus) {
            VkPhysicalDeviceProperties p{}; vkGetPhysicalDeviceProperties(g, &p);
            if (VK_VERSION_MAJOR(p.apiVersion) >= 1 && VK_VERSION_MINOR(p.apiVersion) >= 1) { physical = g; break; }
        }
        vkGetPhysicalDeviceProperties(physical, &devProps);
        vkGetPhysicalDeviceMemoryProperties(physical, &memProps);
        softwareGpu = (std::strstr(devProps.deviceName, "SwiftShader") != nullptr)
                   || (std::strstr(devProps.deviceName, "llvmpipe") != nullptr)
                   || (std::strstr(devProps.deviceName, "softpipe") != nullptr)
                   || (std::strstr(devProps.deviceName, "Emulator") != nullptr);
        cubeSize = softwareGpu ? 128 : 256;

        uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(physical, &qn, nullptr);
        std::vector<VkQueueFamilyProperties> qps(qn);
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &qn, qps.data());
        bool found = false;
        for (uint32_t i = 0; i < qn; ++i) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(physical, i, surface, &present);
            if ((qps[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) { queueFamily = i; found = true; break; }
        }
        if (!found) { LOGE("No graphics+present queue"); return false; }
        float prio = 1.0f;
        VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qci.queueFamilyIndex = queueFamily; qci.queueCount = 1; qci.pQueuePriorities = &prio;
        const char* devExts[] = {"VK_KHR_swapchain"};
        VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
        dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = devExts;
        if (vkCreateDevice(physical, &dci, nullptr, &device) != VK_SUCCESS) { LOGE("vkCreateDevice failed"); return false; }
        vkGetDeviceQueue(device, queueFamily, 0, &queue);

        // Choose swap format: UNORM so our post shader controls gamma/tone mapping.
        uint32_t fmtCount = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &fmtCount, nullptr);
        std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &fmtCount, fmts.data());
        swapFormat = fmts.empty() ? VK_FORMAT_R8G8B8A8_UNORM : fmts[0].format;
        bool picked = false;
        for (auto& f : fmts) {
            if (f.format == VK_FORMAT_R8G8B8A8_UNORM) { swapFormat = f.format; picked = true; break; }
        }
        if (!picked) for (auto& f : fmts) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM) { swapFormat = f.format; picked = true; break; }
        }

        // HDR offscreen format preference.
        {
            VkFormatProperties fp{};
            vkGetPhysicalDeviceFormatProperties(physical, VK_FORMAT_R16G16B16A16_SFLOAT, &fp);
            VkFormatFeatureFlags need = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
            if ((fp.optimalTilingFeatures & need) == need) hdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
            else hdrFormat = VK_FORMAT_R8G8B8A8_UNORM;
        }
        // Depth format preference.
        {
            depthFormat = VK_FORMAT_D32_SFLOAT; depthAspect = VK_IMAGE_ASPECT_DEPTH_BIT;
            VkFormatProperties fp{};
            vkGetPhysicalDeviceFormatProperties(physical, depthFormat, &fp);
            if (!(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
                depthFormat = VK_FORMAT_D24_UNORM_S8_UINT; depthAspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
            }
        }
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s | Vulkan %u.%u.%u | %s | %s | Amazing", devProps.deviceName,
                      VK_VERSION_MAJOR(devProps.apiVersion), VK_VERSION_MINOR(devProps.apiVersion), VK_VERSION_PATCH(devProps.apiVersion),
                      hdrFormat == VK_FORMAT_R16G16B16A16_SFLOAT ? "HDR16F" : "RGBA8", softwareGpu ? "software-adaptive" : "hardware");
        info = buf;
        LOGI("GPU: %s", info.c_str());

        VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        cpci.queueFamilyIndex = queueFamily; cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        if (vkCreateCommandPool(device, &cpci, nullptr, &cmdPool) != VK_SUCCESS) return false;
        VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cbai.commandPool = cmdPool; cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cbai.commandBufferCount = 1;
        vkAllocateCommandBuffers(device, &cbai, &cmd);
        VkSemaphoreCreateInfo smi{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        vkCreateSemaphore(device, &smi, nullptr, &semAvail);
        vkCreateSemaphore(device, &smi, nullptr, &semDone);
        VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        vkCreateFence(device, &fci, nullptr, &fence);
        return createRenderPasses();
    }

    bool createRenderPasses() {
        // ---- rpScene: HDR colour + depth
        {
            VkAttachmentDescription atts[2]{};
            atts[0].format = hdrFormat; atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
            atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; atts[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            atts[1].format = depthFormat; atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
            atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; atts[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
            VkAttachmentReference refs[2] = {{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, {1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
            VkSubpassDescription sub{};
            sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            sub.colorAttachmentCount = 1; sub.pColorAttachments = &refs[0]; sub.pDepthStencilAttachment = &refs[1];
            VkSubpassDependency deps[2]{};
            deps[0].srcSubpass = VK_SUBPASS_EXTERNAL; deps[0].dstSubpass = 0;
            deps[0].srcStageMask = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
            deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            deps[0].srcAccessMask = 0;
            deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            deps[1].srcSubpass = 0; deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
            deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            VkRenderPassCreateInfo rci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
            rci.attachmentCount = 2; rci.pAttachments = atts; rci.subpassCount = 1; rci.pSubpasses = &sub;
            rci.dependencyCount = 2; rci.pDependencies = deps;
            if (vkCreateRenderPass(device, &rci, nullptr, &rpScene) != VK_SUCCESS) return false;
        }
        // ---- rpSingle: HDR colour only (bloom passes)
        {
            VkAttachmentDescription att{};
            att.format = hdrFormat; att.samples = VK_SAMPLE_COUNT_1_BIT;
            att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
            VkSubpassDescription sub{}; sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            sub.colorAttachmentCount = 1; sub.pColorAttachments = &ref;
            VkSubpassDependency deps[2]{};
            deps[0].srcSubpass = VK_SUBPASS_EXTERNAL; deps[0].dstSubpass = 0;
            deps[0].srcStageMask = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT; deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            deps[1].srcSubpass = 0; deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
            deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            VkRenderPassCreateInfo rci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
            rci.attachmentCount = 1; rci.pAttachments = &att; rci.subpassCount = 1; rci.pSubpasses = &sub;
            rci.dependencyCount = 2; rci.pDependencies = deps;
            if (vkCreateRenderPass(device, &rci, nullptr, &rpSingle) != VK_SUCCESS) return false;
        }
        // ---- rpSwap: presentable swapchain image
        {
            VkAttachmentDescription att{};
            att.format = swapFormat; att.samples = VK_SAMPLE_COUNT_1_BIT;
            att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
            VkSubpassDescription sub{}; sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            sub.colorAttachmentCount = 1; sub.pColorAttachments = &ref;
            VkRenderPassCreateInfo rci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
            rci.attachmentCount = 1; rci.pAttachments = &att; rci.subpassCount = 1; rci.pSubpasses = &sub;
            if (vkCreateRenderPass(device, &rci, nullptr, &rpSwap) != VK_SUCCESS) return false;
        }
        return true;
    }

    // =======================================================================
    // Descriptors / samplers
    // =======================================================================
    bool createDescriptors() {
        {
            VkDescriptorSetLayoutBinding b{};
            b.binding = 0; b.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; b.descriptorCount = 1;
            b.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            ci.bindingCount = 1; ci.pBindings = &b;
            if (vkCreateDescriptorSetLayout(device, &ci, nullptr, &uboSetLayout) != VK_SUCCESS) return false;
        }
        {
            VkDescriptorSetLayoutBinding b{};
            b.binding = 0; b.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b.descriptorCount = 1;
            b.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            ci.bindingCount = 1; ci.pBindings = &b;
            if (vkCreateDescriptorSetLayout(device, &ci, nullptr, &texSetLayout) != VK_SUCCESS) return false;
        }
        {
            VkDescriptorSetLayoutBinding b[7]{};
            b[0].binding = 0; b[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; b[0].descriptorCount = 1;
            b[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            for (int i = 1; i < 7; ++i) {
                b[i].binding = i; b[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b[i].descriptorCount = 1;
                b[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            }
            VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            ci.bindingCount = 7; ci.pBindings = b;
            if (vkCreateDescriptorSetLayout(device, &ci, nullptr, &postSetLayout) != VK_SUCCESS) return false;
        }
        VkDescriptorPoolSize sizes[2]{};
        sizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; sizes[0].descriptorCount = 24;
        sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; sizes[1].descriptorCount = 32;
        VkDescriptorPoolCreateInfo pci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pci.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        pci.maxSets = 40; pci.poolSizeCount = 2; pci.pPoolSizes = sizes;
        if (vkCreateDescriptorPool(device, &pci, nullptr, &descPool) != VK_SUCCESS) return false;

        VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sci.magFilter = VK_FILTER_LINEAR; sci.minFilter = VK_FILTER_LINEAR; sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT; sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        sci.maxLod = 1.0f;
        if (vkCreateSampler(device, &sci, nullptr, &sampRepeat) != VK_SUCCESS) return false;
        sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        if (vkCreateSampler(device, &sci, nullptr, &sampClamp) != VK_SUCCESS) return false;
        sci.magFilter = VK_FILTER_NEAREST; sci.minFilter = VK_FILTER_NEAREST;
        if (vkCreateSampler(device, &sci, nullptr, &sampNearest) != VK_SUCCESS) return false;

        // UBO buffer + per-slot sets.
        VkPhysicalDeviceLimits lim = devProps.limits;
        uint32_t align = static_cast<uint32_t>(std::max<VkDeviceSize>(1, lim.minUniformBufferOffsetAlignment));
        uboStride = (static_cast<uint32_t>(sizeof(Ubo)) + align - 1) / align * align;
        VkDeviceSize uboSize = static_cast<VkDeviceSize>(uboStride) * kUboSlots;
        if (!createBuffer(uboSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          uboBuffer, uboMemory, reinterpret_cast<void**>(&uboMapped))) return false;
        std::memset(uboMapped, 0, uboSize);
        VkDescriptorSetLayout layouts[kUboSlots];
        for (int i = 0; i < kUboSlots; ++i) layouts[i] = uboSetLayout;
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = descPool; ai.descriptorSetCount = kUboSlots; ai.pSetLayouts = layouts;
        if (vkAllocateDescriptorSets(device, &ai, uboSets) != VK_SUCCESS) return false;
        for (int i = 0; i < kUboSlots; ++i) {
            VkDescriptorBufferInfo bi{uboBuffer, static_cast<VkDeviceSize>(i) * uboStride, sizeof(Ubo)};
            VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w.dstSet = uboSets[i]; w.dstBinding = 0; w.descriptorCount = 1;
            w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w.pBufferInfo = &bi;
            vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
        }
        // post sets (slot 8 = cube, slot 9 = flat/VR).
        {
            VkDescriptorSetLayout l[2] = {postSetLayout, postSetLayout};
            VkDescriptorSet sets[2]{};
            VkDescriptorSetAllocateInfo pai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            pai.descriptorPool = descPool; pai.descriptorSetCount = 2; pai.pSetLayouts = l;
            if (vkAllocateDescriptorSets(device, &pai, sets) != VK_SUCCESS) return false;
            postSetCube = sets[0]; postSetFlat = sets[1];
        }
        return true;
    }

    void writeTexSet(VkDescriptorSet set, VkImageView view, VkSampler sampler, VkImageLayout layout) {
        VkDescriptorImageInfo ii{sampler, view, layout};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = set; w.dstBinding = 0; w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
        vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
    }

    VkDescriptorSet allocTexSet() {
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = descPool; ai.descriptorSetCount = 1;
        VkDescriptorSetLayout l = texSetLayout; ai.pSetLayouts = &l;
        VkDescriptorSet set = VK_NULL_HANDLE;
        if (vkAllocateDescriptorSets(device, &ai, &set) != VK_SUCCESS) LOGE("allocTexSet failed");
        return set;
    }

    void freeTexSet(VkDescriptorSet& set) {
        if (set) { vkFreeDescriptorSets(device, descPool, 1, &set); set = VK_NULL_HANDLE; }
    }

    void writePostSet(VkDescriptorSet set, int uboSlot, VkImageView scene, VkImageLayout sceneLayout,
                      VkImageView half, VkImageView wide, VkImageView depth, VkImageLayout depthLayout,
                      VkImageView cube) {
        VkDescriptorBufferInfo bi{uboBuffer, static_cast<VkDeviceSize>(uboSlot) * uboStride, sizeof(Ubo)};
        VkDescriptorImageInfo ii[6] = {
            {sampClamp, scene, sceneLayout},
            {sampClamp, half, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampClamp, wide, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampNearest, depth, depthLayout},
            {sampClamp, cube, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampClamp, menuImg.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        };
        VkWriteDescriptorSet w[7]{};
        w[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w[0].dstSet = set; w[0].dstBinding = 0; w[0].descriptorCount = 1;
        w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w[0].pBufferInfo = &bi;
        for (int i = 0; i < 6; ++i) {
            w[i + 1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w[i + 1].dstSet = set;
            w[i + 1].dstBinding = i + 1; w[i + 1].descriptorCount = 1;
            w[i + 1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[i + 1].pImageInfo = &ii[i];
        }
        vkUpdateDescriptorSets(device, 7, w, 0, nullptr);
    }

    // =======================================================================
    // Shader modules & pipelines
    // =======================================================================
    std::vector<uint32_t> loadSpv(const char* name) {
        std::vector<uint32_t> out;
        std::string path = std::string("shaders/") + name;
        AAsset* asset = AAssetManager_open(assets, path.c_str(), AASSET_MODE_BUFFER);
        if (!asset) { LOGE("Missing shader asset %s", path.c_str()); return out; }
        off_t len = AAsset_getLength(asset);
        out.resize((len + 3) / 4);
        AAsset_read(asset, out.data(), len);
        AAsset_close(asset);
        return out;
    }
    VkShaderModule makeModule(const char* name) {
        auto code = loadSpv(name);
        if (code.empty()) return VK_NULL_HANDLE;
        VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        ci.codeSize = code.size() * 4; ci.pCode = code.data();
        VkShaderModule m = VK_NULL_HANDLE;
        if (vkCreateShaderModule(device, &ci, nullptr, &m) != VK_SUCCESS) { LOGE("vkCreateShaderModule(%s) failed", name); return VK_NULL_HANDLE; }
        return m;
    }

    enum BlendMode { BLEND_NONE, BLEND_ADD, BLEND_PREMULT };

    bool createPipeline(PipeId id, const char* vs, const char* fs, VkRenderPass rp, bool depthTest, bool depthWrite,
                        BlendMode blend, const std::vector<VkDescriptorSetLayout>& sets,
                        VkShaderStageFlags pushStages = 0, uint32_t pushSize = 0, bool vertexInput = false,
                        const std::vector<VkVertexInputBindingDescription>& bindings = {},
                        const std::vector<VkVertexInputAttributeDescription>& attrs = {}) {
        // Pipeline layout
        VkPipelineLayoutCreateInfo lci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        lci.setLayoutCount = static_cast<uint32_t>(sets.size()); lci.pSetLayouts = sets.data();
        VkPushConstantRange pcr{};
        if (pushStages != 0 && pushSize > 0) {
            pcr.stageFlags = pushStages; pcr.offset = 0; pcr.size = pushSize;
            lci.pushConstantRangeCount = 1; lci.pPushConstantRanges = &pcr;
        }
        if (vkCreatePipelineLayout(device, &lci, nullptr, &pipeLayouts[id]) != VK_SUCCESS) { LOGE("pipeline layout failed %d", id); return false; }
        VkShaderModule vm = makeModule(vs), fm = makeModule(fs);
        if (!vm || !fm) { LOGE("shader module missing for pipe %d", id); return false; }
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vm; stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fm; stages[1].pName = "main";

        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        if (vertexInput) {
            vi.vertexBindingDescriptionCount = static_cast<uint32_t>(bindings.size()); vi.pVertexBindingDescriptions = bindings.data();
            vi.vertexAttributeDescriptionCount = static_cast<uint32_t>(attrs.size()); vi.pVertexAttributeDescriptions = attrs.data();
        }
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = 1; vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.0f; rs.depthClampEnable = VK_FALSE; rs.rasterizerDiscardEnable = VK_FALSE;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE; ds.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
        ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (blend == BLEND_ADD) {
            cba.blendEnable = VK_TRUE; cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            cba.colorBlendOp = VK_BLEND_OP_ADD; cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            cba.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (blend == BLEND_PREMULT) {
            cba.blendEnable = VK_TRUE; cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cba.colorBlendOp = VK_BLEND_OP_ADD; cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cba.alphaBlendOp = VK_BLEND_OP_ADD;
        } else {
            cba.blendEnable = VK_FALSE;
            cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
            cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            cba.colorBlendOp = VK_BLEND_OP_ADD; cba.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        cb.attachmentCount = 1; cb.pAttachments = &cba;
        VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dsc{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dsc.dynamicStateCount = 2; dsc.pDynamicStates = dyn;
        VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pci.stageCount = 2; pci.pStages = stages;
        pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia; pci.pViewportState = &vp;
        pci.pRasterizationState = &rs; pci.pMultisampleState = &ms; pci.pDepthStencilState = &ds;
        pci.pColorBlendState = &cb; pci.pDynamicState = &dsc;
        pci.layout = pipeLayouts[id]; pci.renderPass = rp; pci.subpass = 0;
        VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pci, nullptr, &pipelines[id]);
        vkDestroyShaderModule(device, vm, nullptr); vkDestroyShaderModule(device, fm, nullptr);
        if (r != VK_SUCCESS) { LOGE("vkCreateGraphicsPipelines failed for pipe %d (%s/%s) res=%d", id, vs, fs, r); return false; }
        return true;
    }

    bool createPipelines() {
        // Descriptor set orders
        const std::vector<VkDescriptorSetLayout> lUbo = {uboSetLayout};
        const std::vector<VkDescriptorSetLayout> lUboTex = {uboSetLayout, texSetLayout};
        const std::vector<VkDescriptorSetLayout> lUboTexTex = {uboSetLayout, texSetLayout, texSetLayout};
        const std::vector<VkDescriptorSetLayout> lPost = {postSetLayout};

        // Vertex layouts
        std::vector<VkVertexInputBindingDescription> meshBind = {
            {0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX},
            {1, sizeof(MeshInstance), VK_VERTEX_INPUT_RATE_INSTANCE}
        };
        std::vector<VkVertexInputAttributeDescription> meshAttr = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24},
            {3, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16},
            {5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32}, {6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 48},
            {7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 64}, {8, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 80}
        };
        std::vector<VkVertexInputBindingDescription> ribbonBind = {{0, sizeof(RibbonVertex), VK_VERTEX_INPUT_RATE_VERTEX}};
        std::vector<VkVertexInputAttributeDescription> ribbonAttr = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32_SFLOAT, 12}
        };
        std::vector<VkVertexInputBindingDescription> lineBind = {{0, sizeof(LineVertex), VK_VERTEX_INPUT_RATE_VERTEX}};
        std::vector<VkVertexInputAttributeDescription> lineAttr = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 28}
        };
        std::vector<VkVertexInputBindingDescription> splatBind = {{0, sizeof(SplatInstance), VK_VERTEX_INPUT_RATE_INSTANCE}};
        std::vector<VkVertexInputAttributeDescription> splatAttr = {
            {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32}, {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 48}
        };

        bool ok = true;
        ok &= createPipeline(PIPE_SKY, "fullscreen.vert.spv", "sky.frag.spv", rpScene, false, false, BLEND_NONE, lUboTex);
        for (int e = 5; e <= 16; ++e) {
            char fsName[32];
            std::snprintf(fsName, sizeof(fsName), "stage%d.frag.spv", e);
            ok &= createPipeline(static_cast<PipeId>(PIPE_STAGE_FIRST + (e - 5)), "fullscreen.vert.spv", fsName,
                                 rpScene, false, false, BLEND_NONE, lUboTexTex);
        }
        ok &= createPipeline(PIPE_MESH, "mesh.vert.spv", "mesh.frag.spv", rpScene, true, true, BLEND_NONE, lUboTex,
                             VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PC4), true, meshBind, meshAttr);
        ok &= createPipeline(PIPE_RIBBON, "ribbon.vert.spv", "ribbon.frag.spv", rpScene, true, false, BLEND_ADD, lUboTex,
                             VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PC4), true, ribbonBind, ribbonAttr);
        ok &= createPipeline(PIPE_SPRITE, "sprite.vert.spv", "sprite.frag.spv", rpScene, true, false, BLEND_ADD, lUbo,
                             VK_SHADER_STAGE_VERTEX_BIT, sizeof(PC4), false);
        ok &= createPipeline(PIPE_GLOWLINE, "glowline.vert.spv", "glowline.frag.spv", rpScene, true, false, BLEND_ADD, lUbo,
                             VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PC4), true, lineBind, lineAttr);
        ok &= createPipeline(PIPE_SPLAT, "splat.vert.spv", "splat.frag.spv", rpScene, false, false, BLEND_PREMULT, lUbo,
                             0, 0, true, splatBind, splatAttr);
        ok &= createPipeline(PIPE_BRIGHT, "fullscreen.vert.spv", "bright.frag.spv", rpSingle, false, false, BLEND_NONE, lUboTex,
                             VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PC4));
        ok &= createPipeline(PIPE_BLUR, "fullscreen.vert.spv", "blur.frag.spv", rpSingle, false, false, BLEND_NONE, lUboTex,
                             VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PC4));
        ok &= createPipeline(PIPE_POST_FLAT, "fullscreen.vert.spv", "postFlat.frag.spv", rpSwap, false, false, BLEND_NONE, lPost);
        ok &= createPipeline(PIPE_POST_CUBE, "fullscreen.vert.spv", "postCube.frag.spv", rpSwap, false, false, BLEND_NONE, lPost);
        if (!ok) LOGE("One or more pipelines failed to create");
        return ok;
    }

    // =======================================================================
    // Static textures / images
    // =======================================================================
    bool createStaticTextures() {
        std::vector<uint8_t> rgba;
        // zome equirect
        {
            generateZomeTexture(1024, 512, rgba);
            zomeImg = createImage2D(1024, 512, VK_FORMAT_R8G8B8A8_UNORM,
                                    VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                                    VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!zomeImg.image || !uploadImage(zomeImg, rgba.data(), rgba.size(), VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)) return false;
        }
        // pattern brushes (RGB = XYZ data, 1-bit mask derived in shader)
        for (int i = 0; i < 3; ++i) {
            generatePatternTexture(i, 256, 128, rgba);
            patternImg[i] = createImage2D(256, 128, VK_FORMAT_R8G8B8A8_UNORM,
                                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                                          VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!patternImg[i].image || !uploadImage(patternImg[i], rgba.data(), rgba.size(), VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)) return false;
        }
        // dummy white
        {
            uint8_t white[16]; std::memset(white, 255, sizeof(white));
            dummyImg = createImage2D(2, 2, VK_FORMAT_R8G8B8A8_UNORM,
                                     VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                                     VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!dummyImg.image || !uploadImage(dummyImg, white, sizeof(white), VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)) return false;
        }
        // world-space 3D menu texture (painted by Android SceneMenuOverlay, uploaded per frame)
        {
            std::vector<uint8_t> transparent(static_cast<size_t>(kMenuW) * kMenuH * 4, 0);
            menuImg = createImage2D(kMenuW, kMenuH, VK_FORMAT_R8G8B8A8_UNORM,
                                    VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                                    VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!menuImg.image || !uploadImage(menuImg, transparent.data(), transparent.size(), VK_IMAGE_ASPECT_COLOR_BIT, 1,
                                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)) return false;
            menuImg.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            if (!createBuffer(transparent.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                              VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                              menuStaging, menuStagingMem, reinterpret_cast<void**>(&menuStagingMapped))) return false;
        }
        // simulation textures (kept in GENERAL layout, updated every frame via copy)
        rdImg = createImage2D(GrayScott::kW, GrayScott::kH, VK_FORMAT_R8G8B8A8_UNORM,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                              VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL);
        if (!rdImg.image) return false;
        if (!uploadImage(rdImg, rd.pixels(), GrayScott::texSize(), VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_GENERAL)) return false;
        rdImg.layout = VK_IMAGE_LAYOUT_GENERAL;
        trailImg = createImage2D(Physarum::kW, Physarum::kH, VK_FORMAT_R8G8B8A8_UNORM,
                                 VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1, VK_IMAGE_VIEW_TYPE_2D,
                                 VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL);
        if (!trailImg.image) return false;
        if (!uploadImage(trailImg, phy.pixels(), Physarum::texSize(), VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_LAYOUT_GENERAL)) return false;
        trailImg.layout = VK_IMAGE_LAYOUT_GENERAL;

        // staging buffers for sim textures
        const size_t sizes[2] = {GrayScott::texSize(), Physarum::texSize()};
        for (int i = 0; i < 2; ++i) {
            if (!createBuffer(sizes[i], VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                              VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                              simStaging[i], simStagingMem[i], reinterpret_cast<void**>(&simStagingMapped[i]))) return false;
        }
        std::memcpy(simStagingMapped[0], rd.pixels(), GrayScott::texSize());
        std::memcpy(simStagingMapped[1], phy.pixels(), Physarum::texSize());

        // texture descriptor sets
        texDummy = allocTexSet(); writeTexSet(texDummy, dummyImg.view, sampClamp, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        texRd = allocTexSet(); writeTexSet(texRd, rdImg.view, sampRepeat, VK_IMAGE_LAYOUT_GENERAL);
        texTrail = allocTexSet(); writeTexSet(texTrail, trailImg.view, sampRepeat, VK_IMAGE_LAYOUT_GENERAL);
        for (int i = 0; i < 3; ++i) {
            texPattern[i] = allocTexSet();
            writeTexSet(texPattern[i], patternImg[i].view, sampRepeat, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        texZome = allocTexSet(); writeTexSet(texZome, zomeImg.view, sampRepeat, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!texDummy || !texRd || !texTrail || !texZome) return false;
        return true;
    }

    bool createCubeTargets() {
        cubeColor = createImage2D(cubeSize, cubeSize, hdrFormat,
                                  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 6,
                                  VK_IMAGE_VIEW_TYPE_2D_ARRAY, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!cubeColor.image) return false;
        for (int i = 0; i < 6; ++i) {
            cubeLayerViews[i] = createImageView(cubeColor.image, hdrFormat, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, i, 1);
            if (!cubeLayerViews[i]) return false;
        }
        cubeDepth = createImage2D(cubeSize, cubeSize, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, 1,
                                  VK_IMAGE_VIEW_TYPE_2D, depthAspect);
        if (!cubeDepth.image) return false;
        for (int i = 0; i < 6; ++i) {
            VkImageView views[2] = {cubeLayerViews[i], cubeDepth.view};
            VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            fi.renderPass = rpScene; fi.attachmentCount = 2; fi.pAttachments = views;
            fi.width = cubeSize; fi.height = cubeSize; fi.layers = 1;
            if (vkCreateFramebuffer(device, &fi, nullptr, &cubeFBs[i]) != VK_SUCCESS) return false;
        }
        // cube post set (UBO slot 8 + dummy flat targets + cube array view)
        writePostSet(postSetCube, kPostSlotCube, dummyImg.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     dummyImg.view, dummyImg.view, dummyImg.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, cubeColor.view);
        return true;
    }

    bool createStaticBuffers() {
        // ---- mesh vertices and indices
        std::vector<Vertex> verts;
        std::vector<uint32_t> indices;
        uint32_t vOffset = 0;
        buildPetalMesh(verts, indices, vOffset, petalIndexOffset);
        petalIndexCount = static_cast<uint32_t>(indices.size()) - petalIndexOffset;
        buildCrystalMesh(verts, indices, vOffset, crystalIndexOffset);
        crystalIndexCount = static_cast<uint32_t>(indices.size()) - crystalIndexOffset;
        VkDeviceSize vSize = verts.size() * sizeof(Vertex);
        VkDeviceSize iSize = indices.size() * sizeof(uint32_t);
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bci.size = vSize; bci.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if (vkCreateBuffer(device, &bci, nullptr, &vertexBuf) != VK_SUCCESS) return false;
        VkMemoryRequirements vr{}; vkGetBufferMemoryRequirements(device, vertexBuf, &vr);
        uint32_t mt = findMemType(vr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = vr.size; ai.memoryTypeIndex = mt;
        if (vkAllocateMemory(device, &ai, nullptr, &vertexMem) != VK_SUCCESS) return false;
        vkBindBufferMemory(device, vertexBuf, vertexMem, 0);
        if (!uploadDeviceBuffer(vertexBuf, verts.data(), vSize)) return false;

        bci.size = iSize; bci.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if (vkCreateBuffer(device, &bci, nullptr, &indexBuf) != VK_SUCCESS) return false;
        vkGetBufferMemoryRequirements(device, indexBuf, &vr);
        ai.allocationSize = vr.size; ai.memoryTypeIndex = findMemType(vr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (vkAllocateMemory(device, &ai, nullptr, &indexMem) != VK_SUCCESS) return false;
        vkBindBufferMemory(device, indexBuf, indexMem, 0);
        if (!uploadDeviceBuffer(indexBuf, indices.data(), iSize)) return false;

        VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (!createBuffer(sizeof(MeshInstance) * kMaxMeshInstances, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, host,
                          instanceBuf, instanceMem, reinterpret_cast<void**>(&instanceMapped))) return false;
        if (!createBuffer(sizeof(RibbonVertex) * kMaxRibbonVerts, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, host,
                          ribbonBuf, ribbonMem, reinterpret_cast<void**>(&ribbonMapped))) return false;
        if (!createBuffer(sizeof(LineVertex) * kMaxLineVerts, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, host,
                          lineBuf, lineMem, reinterpret_cast<void**>(&lineMapped))) return false;
        if (!createBuffer(sizeof(SplatInstance) * kMaxViews * kMaxSplats, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, host,
                          splatBuf, splatMem, reinterpret_cast<void**>(&splatMapped))) return false;
        return true;
    }

    // =======================================================================
    // Swapchain & offscreen targets
    // =======================================================================
    bool createSwapchain() {
        VkSurfaceCapabilitiesKHR caps{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
        uint32_t w = pendingW.load(), h = pendingH.load();
        if (w == 0 || h == 0) { w = caps.currentExtent.width; h = caps.currentExtent.height; }
        extent.width = std::clamp(w, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(h, caps.minImageExtent.height, caps.maxImageExtent.height);
        uint32_t imageCount = std::max(3u, caps.minImageCount);
        if (caps.maxImageCount > 0) imageCount = std::min(imageCount, caps.maxImageCount);
        VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        ci.surface = surface; ci.minImageCount = imageCount; ci.imageFormat = swapFormat;
        ci.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR; ci.imageExtent = extent; ci.imageArrayLayers = 1;
        ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ci.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
        ci.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
        ci.presentMode = VK_PRESENT_MODE_FIFO_KHR; ci.clipped = VK_TRUE;
        if (vkCreateSwapchainKHR(device, &ci, nullptr, &swapchain) != VK_SUCCESS) { LOGE("vkCreateSwapchainKHR failed"); return false; }
        swapWantedW = pendingW.load(); swapWantedH = pendingH.load();
        uint32_t n = 0; vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr);
        swapImages.resize(n); vkGetSwapchainImagesKHR(device, swapchain, &n, swapImages.data());
        swapViews.resize(n); swapFBs.resize(n);
        for (uint32_t i = 0; i < n; ++i) {
            swapViews[i] = createImageView(swapImages[i], swapFormat, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1);
            VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            fi.renderPass = rpSwap; fi.attachmentCount = 1; fi.pAttachments = &swapViews[i];
            fi.width = extent.width; fi.height = extent.height; fi.layers = 1;
            if (vkCreateFramebuffer(device, &fi, nullptr, &swapFBs[i]) != VK_SUCCESS) return false;
        }
        return true;
    }

    void destroySwapchain() {
        for (auto fb : swapFBs) if (fb) vkDestroyFramebuffer(device, fb, nullptr);
        for (auto v : swapViews) if (v) vkDestroyImageView(device, v, nullptr);
        if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
        swapFBs.clear(); swapViews.clear(); swapImages.clear(); swapchain = VK_NULL_HANDLE;
    }

    void destroySceneTargets() {
        if (sceneFB) { vkDestroyFramebuffer(device, sceneFB, nullptr); sceneFB = VK_NULL_HANDLE; }
        for (int i = 0; i < 6; ++i) {
            if (bloomFBs[i]) { vkDestroyFramebuffer(device, bloomFBs[i], nullptr); bloomFBs[i] = VK_NULL_HANDLE; }
            destroyImg(bloomImgs[i]); bloomW[i] = bloomH[i] = 0;
        }
        destroyImg(sceneColor); destroyImg(sceneDepth);
        targetsValid = false;
    }

    float qualityScaleForEffect(int e) const {
        // Per-effect adaptive internal resolution: heavier procedural scenes render fewer
        // pixels and are upscaled by the post pass. Software Vulkan (SwiftShader/llvmpipe)
        // uses a lower tier so the app stays interactive on emulators and CPU fallbacks.
        bool heavy = (e == 5 || e == 7 || e == 10 || e == 11 || e == 14 || e == 15 || e == 16);
        bool medium = (e >= 5 && e <= 13);
        float s;
        if (softwareGpu) s = heavy ? 0.38f : (medium ? 0.44f : 0.48f);
        else s = heavy ? 0.72f : (medium ? 0.80f : 0.86f);
        if (st.outputMode == kOutputVR) s *= 0.84f;
        return s;
    }

    bool createSceneTargets(bool stereo) {
        destroySceneTargets();
        sceneTargetsStereo = stereo;
        float scale = qualityScaleForEffect(st.effect);
        // Stereo render targets are per-eye: each eye uses half the swapchain width so
        // eyeW / sceneH matches the final per-eye viewport aspect (and camera projection).
        eyeW = std::max(48, static_cast<int>(extent.width * (stereo ? 0.5f : 1.0f) * scale));
        sceneH = std::max(48, static_cast<int>(extent.height * scale));
        sceneTotalW = eyeW * (stereo ? 2 : 1);
        sceneColor = createImage2D(sceneTotalW, sceneH, hdrFormat,
                                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 1,
                                   VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        sceneDepth = createImage2D(sceneTotalW, sceneH, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, 1,
                                   VK_IMAGE_VIEW_TYPE_2D, depthAspect, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        if (!sceneColor.image || !sceneDepth.image) { LOGE("scene target creation failed"); return false; }
        VkImageView sViews[2] = {sceneColor.view, sceneDepth.view};
        VkFramebufferCreateInfo sfi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        sfi.renderPass = rpScene; sfi.attachmentCount = 2; sfi.pAttachments = sViews;
        sfi.width = sceneTotalW; sfi.height = sceneH; sfi.layers = 1;
        if (vkCreateFramebuffer(device, &sfi, nullptr, &sceneFB) != VK_SUCCESS) return false;

        const int bw[6] = {std::max(1, sceneTotalW / 4), std::max(1, sceneTotalW / 4), std::max(1, sceneTotalW / 4),
                           std::max(1, sceneTotalW / 16), std::max(1, sceneTotalW / 16), std::max(1, sceneTotalW / 16)};
        const int bh[6] = {std::max(1, sceneH / 4), std::max(1, sceneH / 4), std::max(1, sceneH / 4),
                           std::max(1, sceneH / 16), std::max(1, sceneH / 16), std::max(1, sceneH / 16)};
        for (int i = 0; i < 6; ++i) {
            bloomW[i] = std::max(1, bw[i]); bloomH[i] = std::max(1, bh[i]);
            bloomImgs[i] = createImage2D(bloomW[i], bloomH[i], hdrFormat,
                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 1,
                                         VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            if (!bloomImgs[i].image) return false;
            VkFramebufferCreateInfo bfi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            bfi.renderPass = rpSingle; bfi.attachmentCount = 1; bfi.pAttachments = &bloomImgs[i].view;
            bfi.width = bloomW[i]; bfi.height = bloomH[i]; bfi.layers = 1;
            if (vkCreateFramebuffer(device, &bfi, nullptr, &bloomFBs[i]) != VK_SUCCESS) return false;
        }
        // post descriptor for flat / VR (slot 9)
        writePostSet(postSetFlat, kPostSlotFlat, sceneColor.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     bloomImgs[2].view, bloomImgs[5].view, sceneDepth.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                     dummyImg.view);
        targetsValid = true;
        LOGI("Render targets: swap %ux%u, eye %dx%d, %s scene %dx%d", extent.width, extent.height, eyeW, sceneH, stereo ? "stereo" : "mono", sceneTotalW, sceneH);
        return true;
    }

    bool recreateSwapchainAndTargets(bool stereo) {
        vkDeviceWaitIdle(device);
        destroySceneTargets();
        destroySwapchain();
        if (!createSwapchain()) return false;
        if (!createSceneTargets(stereo)) return false;
        return true;
    }

    // =======================================================================
    // CPU geometry / animations
    // =======================================================================
    Vec3 palColor(float x) const {
        x = clampf(x, 0.0f, 1.0f) * 4.0f;
        int i = std::min(3, std::max(0, static_cast<int>(std::floor(x))));
        float f = x - static_cast<float>(i);
        f = f * f * (3.0f - 2.0f * f);
        int j = std::min(i + 1, 4);
        return {st.palette[i][0] + (st.palette[j][0] - st.palette[i][0]) * f,
                st.palette[i][1] + (st.palette[j][1] - st.palette[i][1]) * f,
                st.palette[i][2] + (st.palette[j][2] - st.palette[i][2]) * f};
    }
    Vec3 palCycColor(float x) const {
        x = fractf(x) * 4.0f;
        int i = static_cast<int>(std::floor(x)) % 4;
        float f = x - std::floor(x);
        f = f * f * (3.0f - 2.0f * f);
        return {st.palette[i][0] + (st.palette[i + 1][0] - st.palette[i][0]) * f,
                st.palette[i][1] + (st.palette[i + 1][1] - st.palette[i][1]) * f,
                st.palette[i][2] + (st.palette[i + 1][2] - st.palette[i][2]) * f};
    }

    static void fillMeshInstance(MeshInstance& mi, const Mat4& m, const Vec3& color, float glow, float phase, float seed) {
        std::memcpy(mi.model, m.m, sizeof(mi.model));
        mi.color[0] = color.x * 1.06f; mi.color[1] = color.y * 1.06f; mi.color[2] = color.z * 1.06f; mi.color[3] = glow;
        mi.params[0] = 0; mi.params[1] = phase; mi.params[2] = seed; mi.params[3] = 0;
    }

    static float audioCurve(float v) {
        v = clampf(v, 0.0f, 1.0f);
        return clampf(std::pow(v, 0.65f) * 1.15f, 0.0f, 1.0f);
    }

    void buildMeshes() {
        std::vector<MeshInstance> petals, crystals;
        petals.reserve(256); crystals.reserve(256);
        const float T = st.simT;
        const float beat = st.beatPulse;
        const int e = st.effect;
        const float aspect = static_cast<float>(extent.width) / static_cast<float>(std::max(1u, extent.height));
        const float spread = clampf(aspect / 1.78f, 0.75f, 1.15f);
        const float aBass = audioCurve(st.audioBass);
        const float aMid = audioCurve(st.audioMid);
        const float aHigh = audioCurve(st.audioTreble);
        const float aLevel = audioCurve(st.audioLevel);

        auto addPetal = [&](const Vec3& center, float az, float r0, float tilt, float cant, float twist,
                            float len, float wide, const Vec3& color, float glow, float phase, float seed) {
            Mat4 m = composePetalModel(center, az, r0, tilt, cant, twist, len, wide);
            MeshInstance mi{}; fillMeshInstance(mi, m, color, glow, phase, seed); petals.push_back(mi);
        };
        auto addCrystal = [&](const Vec3& pos, float rx, float ry, float rz, float sx, float sy, float sz,
                              const Vec3& color, float glow, float phase, float seed) {
            Mat4 m = composeCrystalModel(pos, rx, ry, rz, sx, sy, sz);
            MeshInstance mi{}; fillMeshInstance(mi, m, color, glow, phase, seed); mi.params[0] = 1; crystals.push_back(mi);
        };

        if (e == 0) {
            // Lotus Mandala: four unfolding rings and a crystal heart.
            Vec3 C(0.0f, 0.0f, -3.25f);
            const int ns[4] = {13, 9, 7, 5};
            const float r0s[4] = {0.28f, 0.17f, 0.10f, 0.05f};
            const float lens[4] = {1.24f, 0.98f, 0.78f, 0.55f};
            // Outer rings lie flat and wide; inner rings stand up toward the viewer and occlude them.
            const float tilts[4] = {0.10f, 0.30f, 0.58f, 0.88f};
            const float cols[4] = {0.04f, 0.32f, 0.61f, 0.90f};
            float rot = T * (0.07f + 0.22f * aBass);
            for (int r = 0; r < 4; ++r) {
                for (int k = 0; k < ns[r]; ++k) {
                    float fk = static_cast<float>(k);
                    float az = rot + fk * kTau / ns[r] + r * 0.35f + 0.04f * std::sin(T * 0.3f + r);
                    float unfold = 0.5f + 0.5f * std::sin(T * (0.55f + 0.1f * r) - r * 0.8f + fk * 0.15f);
                    float len = lens[r] * (0.90f + 0.14f * unfold + 0.04f * beat + 0.24f * aBass + 0.10f * aHigh);
                    float tilt = tilts[r] + (0.07f + 0.03f * r) * std::sin(T * (0.8f + 0.4f * aMid) + r * 1.4f + fk * 0.5f)
                               + 0.06f * (1.0f - unfold) + 0.12f * aMid * std::sin(T * 1.1f + fk * 0.7f + r);
                    float cant = 0.12f * std::sin(T * 0.6f + az * 2.0f + r) + 0.10f * aMid;
                    float twist = 0.22f * std::sin(T * (0.5f + 0.4f * aMid) + fk) + 0.20f * aMid;
                    float colIdx = cols[r] + 0.07f * std::sin(T * 0.25f + az * 2.0f) + 0.16f * aMid;
                    addPetal(C, az, r0s[r] * (1.0f + 0.04f * beat + 0.10f * aBass), tilt, cant, twist, len,
                             1.0f + 0.08f * std::sin(T * 0.4f + r + fk) + 0.12f * aHigh, palColor(colIdx),
                             0.80f + 0.22f * beat + 0.10f * unfold + 0.35f * aHigh, hash11(fk * 7.1f + r * 3.3f), hash11(fk * 2.7f + r * 5.1f));
                }
            }
            for (int k = 0; k < 6; ++k) {
                float a = T * 0.45f + k * kTau / 6.0f;
                float cr = 0.14f * (1.0f + 0.35f * aBass + 0.15f * aMid);
                Vec3 p(C.x + std::cos(a) * cr, C.y + std::sin(a) * cr, C.z + 0.16f);
                float s = (0.070f + 0.028f * beat) * (1.0f + 0.45f * aHigh);
                addCrystal(p, T * 0.4f + k, a, T * 0.3f, s, s * (1.5f + 0.5f * beat), s, palColor(0.95f + 0.05f * aMid),
                           1.15f + 0.45f * aHigh, hash11(k * 1.3f), hash11(k * 2.1f));
            }
        } else if (e == 1) {
            // Helix Spirals: petals and crystals wrapped around a double helix.
            for (int i = 0; i < 52; ++i) {
                float fi = static_cast<float>(i);
                float a = fi * 0.44f + T * (0.55f + 0.45f * aMid);
                float R = (0.94f + 0.16f * std::sin(fi * 0.37f + T * 0.3f)) * (1.0f + 0.28f * aBass);
                float z = -3.25f + 1.45f * (1.0f + 0.20f * aHigh) * std::cos(fi * 0.23f + T * 0.22f);
                Vec3 p(std::cos(a) * R, std::sin(a) * R * 0.78f, z);
                Vec3 col = palColor(fractf(fi * 0.093f + T * 0.025f + 0.12f * aMid));
                if (i % 3 == 0) {
                    addPetal(p, a + 1.2f + 0.4f * std::sin(T * 0.5f + fi), 0.0f, 0.55f + 0.3f * std::sin(fi + T) + 0.15f * aMid,
                             0.25f * std::sin(T + fi), 0.35f * std::sin(fi * 1.3f + T * (0.4f + 0.4f * aMid)),
                             (0.34f + 0.12f * hash11(fi + 1.0f)) * (1.0f + 0.35f * aHigh), 1.0f, col,
                             1.0f + 0.2f * beat + 0.35f * aHigh, hash11(fi * 1.7f), hash11(fi * 2.9f));
                } else {
                    float s = (0.065f + 0.075f * hash11(fi * 3.1f + 0.5f)) * (1.0f + 0.35f * aHigh);
                    addCrystal(p, T * 0.5f + fi, a + fi, T * 0.3f + fi * 0.7f, s, s * (1.6f + 0.2f * beat), s, col, 1.15f + 0.40f * aHigh,
                               hash11(fi * 4.1f), hash11(fi * 6.3f));
                }
            }
        } else if (e == 2) {
            // Flowing ribbons: drifting petals and crystals released around the streams.
            for (int i = 0; i < 30; ++i) {
                float fi = static_cast<float>(i);
                float rad = (0.62f + 1.15f * hash11(fi * 1.7f + 2.0f)) * (1.0f + 0.22f * aBass);
                float ang = hash11(fi * 2.3f + 1.0f) * kTau + T * (0.10f + 0.08f * hash11(fi * 3.1f) + 0.28f * aMid);
                float z = -2.4f - 2.2f * hash11(fi * 5.7f + 0.5f) * (1.0f + 0.16f * aHigh);
                float y = std::sin(ang) * rad * 0.72f + 0.24f * (1.0f + 0.35f * aBass) * std::sin(T * (0.6f + 0.4f * aMid) + fi * 1.7f);
                Vec3 p(std::cos(ang) * rad * 1.12f * spread, y, z);
                addPetal(p, ang + 1.6f + T * 0.2f + 0.4f * std::sin(T * 0.4f + fi), 0.0f,
                         0.45f + 0.55f * hash11(fi * 4.3f + 0.2f) + 0.15f * std::sin(T + fi) + 0.15f * aMid,
                         0.22f * std::sin(T * 0.7f + fi), 0.5f * std::sin(T * (0.5f + 0.4f * aMid) + fi * 2.0f),
                         (0.22f + 0.20f * hash11(fi * 6.1f + 0.9f)) * (1.0f + 0.35f * aHigh), 1.0f,
                         palColor(fractf(fi * 0.137f + 0.2f + 0.12f * aMid)),
                         0.9f + 0.2f * beat + 0.35f * aHigh, hash11(fi * 1.3f), hash11(fi * 2.3f));
            }
            for (int i = 0; i < 20; ++i) {
                float fi = static_cast<float>(i) + 0.5f;
                float rad = (0.7f + 1.2f * hash11(fi * 2.9f + 4.0f)) * (1.0f + 0.22f * aBass);
                float ang = hash11(fi * 1.9f + 6.0f) * kTau - T * (0.08f + 0.07f * hash11(fi * 3.7f) + 0.26f * aMid);
                Vec3 p(std::cos(ang) * rad * 1.15f * spread, std::sin(ang) * rad * 0.68f,
                       -2.2f - 2.6f * hash11(fi * 4.9f + 1.1f) * (1.0f + 0.16f * aHigh));
                float s = (0.05f + 0.06f * hash11(fi * 5.3f)) * (1.0f + 0.35f * aHigh);
                addCrystal(p, T * 0.4f + fi, ang, T * 0.5f + fi, s, s * 1.8f, s,
                           palColor(fractf(fi * 0.17f + 0.1f + 0.12f * aMid)), 1.1f + 0.4f * aHigh,
                           hash11(fi * 7.1f), hash11(fi * 8.3f));
            }
        } else if (e == 3) {
            // Swarm Vortex: crystals and petals caught in twin vortices.
            for (int i = 0; i < 44; ++i) {
                float fi = static_cast<float>(i);
                float side = (i % 2 == 0) ? 1.0f : -1.0f;
                float r = (0.18f + 0.85f * hash11(fi * 2.1f + 0.3f)) * (1.0f + 0.20f * aBass);
                float th = fi * 1.3f + T * (0.5f + 0.6f / (0.4f + r) + 0.50f * aMid) * side;
                Vec3 p(side * 0.88f * (1.0f + 0.12f * aBass) + std::cos(th) * r,
                       0.04f * std::sin(T * 0.4f + side) + std::sin(th) * r * 0.82f + 0.06f * aMid * std::sin(T * 0.9f + fi),
                       -3.45f + (hash11(fi * 3.7f) - 0.5f) * 1.7f * (1.0f + 0.45f * aHigh));
                Vec3 col = palColor(fractf(fi * 0.173f + 0.1f + side * 0.12f + T * 0.02f + 0.12f * aMid));
                if (i % 4 == 0) {
                    addPetal(p, th + 1.5f, 0.0f, 0.6f + 0.4f * std::sin(fi + T) + 0.15f * aMid,
                             0.3f * std::sin(T + fi), 0.4f * std::sin(fi * 2.0f + T * (0.5f + 0.4f * aMid)),
                             (0.28f + 0.16f * hash11(fi * 4.1f)) * (1.0f + 0.35f * aHigh), 1.0f, col,
                             1.0f + 0.45f * aHigh, hash11(fi * 1.1f), hash11(fi * 2.2f));
                } else {
                    float s = (0.055f + 0.075f * hash11(fi * 4.7f)) * (1.0f + 0.35f * aHigh);
                    addCrystal(p, T * 0.6f + fi, th, T * 0.4f + fi * 0.6f, s, s * (1.7f + 0.3f * beat), s, col, 1.2f + 0.45f * aHigh,
                               hash11(fi * 5.1f), hash11(fi * 6.7f));
                }
            }
        } else if (e == 4) {
            // Particle Fields: near and mid-field elemental petals and crystals.
            for (int i = 0; i < 44; ++i) {
                float fi = static_cast<float>(i);
                float x = (hash11(fi * 1.31f + 0.4f) - 0.5f) * 4.8f * spread + 0.16f * aMid * std::sin(T * 0.7f + fi * 1.3f);
                float y = (hash11(fi * 2.17f + 1.4f) - 0.5f) * 2.5f + 0.10f * (1.0f + 0.45f * aBass) * std::sin(T * (0.45f + 0.4f * aMid) + fi * 1.9f);
                float z = -1.8f - 3.4f * hash11(fi * 3.53f + 2.4f) * (1.0f + 0.15f * aHigh);
                Vec3 p(x, y, z);
                float len = (0.16f + 0.22f * hash11(fi * 4.71f + 3.1f)) * (1.0f + 0.35f * aHigh);
                Vec3 col = palColor(fractf(fi * 0.181f + 0.08f + T * 0.015f + 0.12f * aMid));
                if (i % 2 == 0) {
                    addPetal(p, T * (0.12f + 0.1f * hash11(fi * 5.1f) + 0.18f * aBass) + fi * 1.7f, 0.0f,
                             0.5f + 0.5f * std::sin(T * 0.5f + fi * 1.3f) + 0.2f * aMid, 0.3f * std::sin(T * 0.4f + fi),
                             0.4f * std::sin(T * (0.35f + 0.35f * aMid) + fi * 2.0f),
                             len, 1.0f, col, 0.85f + 0.25f * std::sin(T * 1.2f + fi) + 0.35f * aHigh,
                             hash11(fi * 6.1f), hash11(fi * 7.3f));
                } else {
                    float s = (0.045f + 0.07f * hash11(fi * 4.1f + 0.8f)) * (1.0f + 0.35f * aHigh);
                    addCrystal(p, T * 0.3f + fi, T * 0.2f + fi * 1.1f, T * 0.25f + fi, s, s * (1.6f + 0.4f * hash11(fi)), s, col,
                               1.1f + 0.35f * aHigh, hash11(fi * 8.1f), hash11(fi * 9.3f));
                }
            }
        } else if (e == 6) {
            // Alchemy Pulse: energy-coloured rosette + elemental crystal ring.
            Vec3 C(0.0f, 0.0f, -3.2f);
            // Outer flat ring coloured by the four energy buffers.
            for (int k = 0; k < 12; ++k) {
                float fi = static_cast<float>(k);
                float az = fi * kTau / 12.0f + T * (0.10f + 0.18f * aMid) + 0.12f * std::sin(T * (0.4f + 0.4f * aMid) + fi) + 0.12f * aBass * std::sin(fi);
                float len = 1.16f * (0.90f + 0.10f * st.energies[k % 4] + 0.10f * beat) * (1.0f + 0.25f * aBass);
                float tilt = 0.14f + 0.12f * std::sin(T * 0.9f + fi * 1.3f) + 0.15f * aMid * std::sin(T * 1.2f + fi);
                float colIdx = 0.10f + 0.25f * static_cast<float>(k % 4) + 0.05f * std::sin(T * 0.5f + fi) + 0.10f * aMid;
                addPetal(C, az, 0.24f, tilt, 0.14f * std::sin(T * 0.6f + fi), 0.20f * std::sin(T * (0.5f + 0.5f * aMid) + fi),
                         len, 1.0f, palColor(colIdx), 0.85f + 0.30f * beat + 0.2f * st.energies[k % 4] + 0.35f * aHigh,
                         hash11(fi * 2.3f + 0.7f), hash11(fi * 3.9f + 0.1f));
            }
            // Inner upright ring in warm palette highlights.
            for (int k = 0; k < 8; ++k) {
                float fi = static_cast<float>(k);
                float az = fi * kTau / 8.0f - T * (0.08f + 0.16f * aMid) + 0.2f + 0.10f * aHigh * std::sin(fi * 1.7f);
                float len = 0.70f * (0.9f + 0.12f * st.energies[(k + 2) % 4] + 0.10f * beat) * (1.0f + 0.24f * aMid);
                float tilt = 0.74f + 0.20f * std::sin(T * 0.8f + fi * 1.1f) + 0.14f * aHigh;
                addPetal(C, az, 0.08f, tilt, 0.15f * std::sin(T * 0.7f + fi), 0.22f * std::sin(T * (0.5f + 0.5f * aMid) + fi * 2.0f),
                         len, 1.0f, palColor(0.74f + 0.16f * static_cast<float>(k % 2) + 0.10f * aHigh),
                         0.95f + 0.35f * beat + 0.35f * aHigh, hash11(fi * 4.3f + 1.7f), hash11(fi * 5.1f + 2.3f));
            }
            for (int k = 0; k < 24; ++k) {
                float fi = static_cast<float>(k);
                float a = fi * kTau / 24.0f * 1.6f + T * (0.18f + 0.22f * aMid);
                float rad = (k < 14) ? (1.02f + 0.10f * beat + 0.06f * std::sin(T * 0.7f + fi)) : (0.34f + 0.04f * std::sin(T + fi * 2.0f));
                rad *= 1.0f + 0.22f * aBass + 0.10f * aHigh;
                Vec3 p(std::cos(a) * rad, std::sin(a) * rad * 0.92f, -3.2f + 0.25f * std::sin(a * 2.0f + T * 0.6f));
                float s = (k < 14 ? 0.075f + 0.075f * beat + 0.045f * st.energies[k % 4] : 0.045f + 0.03f * beat) * (1.0f + 0.35f * aHigh);
                addCrystal(p, T * 0.5f + fi, a, T * 0.4f + fi, s, s * (1.7f + 0.4f * beat), s,
                           palColor(0.10f + 0.25f * static_cast<float>(k % 4)), 1.25f + 0.25f * beat,
                           hash11(fi * 5.3f + 1.2f), hash11(fi * 7.7f + 4.4f));
            }
        } else if (e == 8) {
            // Turing Bloom: five rings (11, 9, 7, 5, 3 petals) with RD textures.
            Vec3 C(0.0f, 0.0f, -3.15f);
            const int ns[5] = {11, 9, 7, 5, 3};
            const float lens[5] = {1.28f, 1.17f, 1.02f, 0.86f, 0.67f};
            const float tilts[5] = {0.16f, 0.44f, 0.74f, 1.04f, 1.30f};
            const float r0s[5] = {0.03f, 0.03f, 0.028f, 0.024f, 0.02f};
            for (int r = 0; r < 5; ++r) {
                for (int k = 0; k < ns[r]; ++k) {
                    float fk = static_cast<float>(k);
                    float az = fk * kTau / ns[r] + r * 0.32f + 0.08f * std::sin(T * (0.25f + 0.40f * aMid) + r * 1.1f + 0.5f * aMid);
                    float len = lens[r] * (1.0f + 0.015f * std::sin(T * 0.8f + r + fk * 0.2f)) * (1.0f + 0.18f * aBass + 0.08f * aHigh);
                    float tilt = tilts[r] + 0.05f * std::sin(T * 0.7f + fk * 0.4f + r) + 0.04f * (beat - 0.5f)
                               + 0.16f * aMid * std::sin(T * 0.9f + fk * 0.6f + r);
                    float cant = 0.06f * std::sin(T * 0.5f + fk + r);
                    float twist = 0.12f * std::sin(T * (0.4f + 0.4f * aMid) + fk * 2.0f + r) + 0.12f * aMid;
                    addPetal(C, az, r0s[r], tilt, cant, twist, len, 1.0f + 0.04f * std::sin(fk * 1.3f + r),
                             palColor(clampf(0.62f + 0.12f * aMid + 0.08f * aHigh, 0.0f, 1.0f)),
                             1.0f + 0.22f * beat + 0.06f * std::sin(T * 1.3f + fk + r) + 0.35f * aHigh,
                             hash11(fk * 3.3f + r * 9.1f + 0.4f), hash11(fk * 1.9f + r * 4.7f + 0.2f));
                }
            }
            float cs = 1.0f + 0.35f * aHigh + 0.15f * aBass;
            addCrystal(Vec3(C.x, C.y, C.z + 0.18f), T * 0.3f, 0.5f, T * 0.25f, 0.09f * cs, (0.16f + 0.05f * beat) * cs, 0.09f * cs,
                       palColor(0.95f), 1.3f + 0.4f * aHigh, 0.4f, 0.8f);
        } else if (e == 16) {
            // Aurora Mycelium: drifting luminous petals around the canopy.
            for (int i = 0; i < 18; ++i) {
                float fi = static_cast<float>(i);
                float a = fi * kTau / 18.0f + T * (0.06f + 0.15f * aMid) + 0.2f * std::sin(T * 0.3f + fi * 1.7f);
                float rad = (0.82f + 0.42f * hash11(fi * 2.1f + 0.5f)) * (1.0f + 0.20f * aBass);
                Vec3 p(std::cos(a) * rad * 1.15f * spread, 0.02f + std::sin(a) * rad * 0.62f + 0.08f * std::sin(T * 0.5f + fi),
                       -3.0f - 1.0f * hash11(fi * 3.3f) * (1.0f + 0.14f * aHigh));
                addPetal(p, a + 1.6f + 0.4f * std::sin(T * 0.4f + fi), 0.0f, 0.55f + 0.3f * std::sin(T * 0.4f + fi) + 0.15f * aMid,
                         0.2f * std::sin(T * 0.5f + fi), 0.3f * std::sin(T * (0.3f + 0.4f * aMid) + fi * 2.0f),
                         (0.20f + 0.17f * hash11(fi * 4.9f + 0.3f)) * (1.0f + 0.35f * aHigh), 1.0f,
                         palColor(fractf(0.62f + 0.25f * hash11(fi * 1.3f) + 0.12f * aMid)),
                         1.05f + 0.25f * beat + 0.35f * aHigh, hash11(fi * 5.1f), hash11(fi * 6.7f));
            }
            for (int i = 0; i < 10; ++i) {
                float fi = static_cast<float>(i);
                float a = fi * kTau / 10.0f - T * 0.08f;
                Vec3 p(std::cos(a) * 1.05f * spread * (1.0f + 0.18f * aBass), -0.14f + 0.18f * std::sin(a * 2.0f + T * 0.4f),
                       -2.7f - 0.7f * hash11(fi * 2.7f) * (1.0f + 0.16f * aHigh));
                float s = (0.045f + 0.04f * hash11(fi * 3.1f)) * (1.0f + 0.35f * aHigh);
                addCrystal(p, T * 0.4f + fi, a, T * 0.3f + fi, s, s * (1.6f + 0.4f * beat), s, palColor(0.85f + 0.08f * aMid),
                           1.2f + 0.4f * aHigh, hash11(fi * 7.3f), hash11(fi * 8.1f));
            }
        }

        size_t total = petals.size() + crystals.size();
        if (total > static_cast<size_t>(kMaxMeshInstances)) {
            petals.resize(std::min(petals.size(), static_cast<size_t>(kMaxMeshInstances)));
            size_t room = kMaxMeshInstances - petals.size();
            if (crystals.size() > room) crystals.resize(room);
            total = petals.size() + crystals.size();
        }
        petalInstances = static_cast<uint32_t>(petals.size());
        crystalInstances = static_cast<uint32_t>(crystals.size());
        meshInstances = petalInstances + crystalInstances;
        if (petalInstances) std::memcpy(instanceMapped, petals.data(), petalInstances * sizeof(MeshInstance));
        if (crystalInstances) std::memcpy(instanceMapped + petalInstances, crystals.data(), crystalInstances * sizeof(MeshInstance));
    }

    void buildRibbons() {
        const float T = st.simT;
        const float aBass = audioCurve(st.audioBass);
        const float aMid = audioCurve(st.audioMid);
        const float aHigh = audioCurve(st.audioTreble);
        const float aLevel = audioCurve(st.audioLevel);
        size_t cursor = 0;
        auto appendLayer = [&](int layer, auto centerFn, auto sideFn, float width, float uRepeat, float scroll, int segs) {
            ribbonVertOffsets[layer] = static_cast<uint32_t>(cursor);
            std::vector<RibbonVertex> L(segs + 1), R(segs + 1);
            for (int i = 0; i <= segs; ++i) {
                float s = static_cast<float>(i) / segs;
                float eps = 0.002f;
                Vec3 c = centerFn(s);
                Vec3 c1 = centerFn(std::min(1.001f, s + eps));
                Vec3 c0 = centerFn(std::max(-0.001f, s - eps));
                Vec3 tan = normalize(c1 - c0);
                Vec3 side = normalize(sideFn(s, c, tan));
                float w = width * (0.74f + 0.26f * std::sin(kPi * clampf(s * 1.08f, 0.0f, 1.0f)) + 0.12f * std::sin(s * 16.0f + T * 1.1f + layer * 1.7f));
                w *= 1.0f + 0.30f * aBass + 0.14f * aHigh + 0.08f * aMid * std::sin(s * 12.0f + T * 2.0f + layer);
                w = std::max(0.02f, w);
                Vec3 a = c - side * (w * 0.5f), b = c + side * (w * 0.5f);
                float u = s * uRepeat + scroll * T + layer * 0.37f + 0.22f * aLevel + 0.10f * aHigh * std::sin(s * 8.0f + T);
                L[i].pos[0] = a.x; L[i].pos[1] = a.y; L[i].pos[2] = a.z; L[i].uv[0] = u; L[i].uv[1] = 0.0f;
                R[i].pos[0] = b.x; R[i].pos[1] = b.y; R[i].pos[2] = b.z; R[i].uv[0] = u + 0.12f; R[i].uv[1] = 1.0f;
            }
            uint32_t added = 0;
            for (int i = 0; i < segs; ++i) {
                if (cursor + 6 > static_cast<size_t>(kMaxRibbonVerts)) break;
                ribbonMapped[cursor++] = L[i]; ribbonMapped[cursor++] = R[i]; ribbonMapped[cursor++] = L[i + 1];
                ribbonMapped[cursor++] = R[i]; ribbonMapped[cursor++] = R[i + 1]; ribbonMapped[cursor++] = L[i + 1];
                added += 6;
            }
            ribbonVertCounts[layer] = added;
        };
        // Layer 0: conical helix band around the view axis.
        appendLayer(0, [&](float s) {
            float a = s * kTau * 2.0f + T * (0.42f + 0.45f * aMid);
            float R = (1.22f + 0.16f * std::sin(s * 10.0f + T * 0.5f)) * (1.0f + 0.24f * aBass);
            return Vec3(std::cos(a) * R, std::sin(a) * R * 0.72f + 0.08f * std::sin(a * 2.0f + T * 0.3f),
                        -3.55f + 3.6f * (1.0f + 0.15f * aHigh) * (s - 0.5f));
        }, [&](float s, const Vec3& c, const Vec3& tan) {
            float a = s * kTau * 2.0f + T * (0.42f + 0.45f * aMid);
            Vec3 radial(std::cos(a), std::sin(a) * 0.9f, 0.0f);
            return cross(tan, radial);
        }, 0.34f, 2.5f, 0.15f, 144);
        // Layer 1: flowing S-curve banner across the stage.
        appendLayer(1, [&](float s) {
            float x = -3.2f * (1.0f + 0.10f * aBass) + 6.4f * (1.0f + 0.10f * aBass) * s;
            float y = 0.62f * (1.0f + 0.35f * aMid) * std::sin(s * 5.2f + T * (0.48f + 0.35f * aMid))
                    + 0.22f * (1.0f + 0.35f * aHigh) * std::sin(s * 11.0f - T * (0.65f + 0.45f * aMid));
            float z = -3.25f + 0.85f * (1.0f + 0.25f * aHigh) * std::sin(s * 6.1f + T * 0.33f);
            return Vec3(x, y, z);
        }, [&](float s, const Vec3& c, const Vec3& tan) {
            return cross(tan, normalize(Vec3(0.0f, 0.0f, 0.0f) - c));
        }, 0.34f, 3.2f, -0.22f, 144);
        // Layer 2: weaving Lissajous tendril.
        appendLayer(2, [&](float s) {
            float a = s * kTau * 1.25f + T * (0.24f + 0.35f * aMid);
            float x = 1.45f * (1.0f + 0.22f * aBass) * std::sin(a * 1.3f + 0.4f);
            float y = 0.72f * (1.0f + 0.30f * aMid) * std::sin(a * 2.0f + 0.8f) + 0.15f * std::sin(a * 0.7f);
            float z = -3.15f + 0.85f * (1.0f + 0.28f * aHigh) * std::sin(a + 0.5f);
            return Vec3(x, y, z);
        }, [&](float s, const Vec3& c, const Vec3& tan) {
            return cross(tan, normalize(Vec3(0.0f, 0.0f, 0.0f) - c));
        }, 0.26f, 2.2f, 0.10f, 144);
    }

    void ribbonMask(float out[3]) const {
        out[0] = out[1] = out[2] = 0.0f;
        switch (st.effect) {
            case 0: out[1] = 0.20f; out[2] = 0.40f; break;
            case 1: out[0] = 0.62f; out[1] = 0.42f; out[2] = 0.55f; break;
            case 2: out[0] = 0.62f; out[1] = 0.60f; out[2] = 0.58f; break;
            case 3: out[0] = 0.36f; out[2] = 0.32f; break;
            case 4: out[2] = 0.28f; break;
            case 6: out[0] = 0.52f; out[1] = 0.36f; out[2] = 0.52f; break;
            default: break;
        }
    }

    void buildTreeLines() {
        lineVertCount = 0; blossomVertOffset = 0; blossomVertCount = 0;
        if (st.effect != 10 && st.effect != 16) return;
        const float T = st.simT;
        const float aBass = audioCurve(st.audioBass);
        const float aMid = audioCurve(st.audioMid);
        const float aHigh = audioCurve(st.audioTreble);
        float grow = 1.0f, env = 1.0f;
        if (st.effect == 10) {
            float lt = std::fmod(T + 1.5f, 26.0f);
            grow = clampf(lt / 15.0f + 0.12f * aBass, 0.0f, 1.0f);
            env = smoothstepf(0.0f, 0.45f, lt) * (1.0f - smoothstepf(24.6f, 25.8f, lt));
        } else {
            float lt = std::fmod(T + 4.0f, 30.0f);
            grow = clampf(0.86f + 0.14f * clampf(lt / 11.0f, 0.0f, 1.0f) + 0.08f * aBass, 0.0f, 1.0f);
            env = 1.0f;
        }
        const float birthLim = grow * (tree.maxBirth + 0.8f);
        const float tanHalf = std::tan(kFlatFovY * 0.5f);
        const float viewH = 2.0f * kStageDepth * tanHalf;
        const float zPlane = -kStageDepth;
        auto addLineVert = [&](const Vec3& p, const Vec4& col, const Vec2& uv) {
            if (lineVertCount >= static_cast<uint32_t>(kMaxLineVerts)) return;
            LineVertex& v = lineMapped[lineVertCount++];
            v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
            v.color[0] = col.x; v.color[1] = col.y; v.color[2] = col.z; v.color[3] = col.w;
            v.uv[0] = uv.x; v.uv[1] = uv.y;
        };
        float maxW = 0.03f;
        for (const auto& n : tree.nodes) maxW = std::max(maxW, n.width);
        for (const auto& seg : tree.segments) {
            if (seg.birth > birthLim) continue;
            if (lineVertCount + 6 > static_cast<uint32_t>(kMaxLineVerts)) break;
            float birthFrac = seg.birth / std::max(1.0f, tree.maxBirth);
            float sway = (0.020f + 0.038f * aMid) * std::sin(T * (0.7f + 0.6f * aMid) + seg.birth * 0.45f + seg.a.y * 5.0f + 2.0f * aBass)
                       * smoothstepf(0.05f, 0.55f, birthFrac);
            Vec3 a(seg.a.x * viewH, seg.a.y * viewH, zPlane);
            Vec3 b(seg.b.x * viewH + sway, seg.b.y * viewH + sway * 0.4f, zPlane);
            Vec3 dir = normalize(Vec3(b.x - a.x, b.y - a.y, 0.0f));
            Vec3 perp(-dir.y, dir.x, 0.0f);
            float hw = (0.0016f + seg.width * 0.62f) * viewH + 0.004f;
            hw *= 1.0f + 0.28f * aBass + 0.14f * aHigh;
            // Branch tip taper gives a calligraphic, luminous root silhouette.
            Vec3 a0 = a - perp * hw, a1 = a + perp * hw;
            Vec3 b0 = b - perp * hw * 0.62f, b1 = b + perp * hw * 0.62f;
            float tcol = clampf(birthFrac, 0.0f, 1.0f);
            float heightMix = smoothstepf(-0.42f, 0.28f, seg.b.y);
            Vec3 base = (st.effect == 16) ? palColor(clampf(0.10f + 0.78f * tcol + 0.12f * heightMix + 0.12f * aMid, 0.0f, 1.0f))
                                           : palColor(clampf(0.08f + 0.62f * tcol + 0.25f * heightMix + 0.12f * aMid, 0.0f, 1.0f));
            if (st.effect == 16) base = base * 0.82f + Vec3(1.0f, 0.72f, 0.28f) * (0.24f + 0.16f * aHigh);
            float pulse = 0.82f + 0.18f * std::sin(T * (2.2f + 2.0f * aHigh) + seg.birth * 1.3f + seg.b.y * 9.0f);
            float alpha = (0.50f + 0.48f * tcol + 0.14f * heightMix) * env * pulse * (st.effect == 16 ? 0.80f : 0.95f)
                        * (0.88f + 0.26f * aHigh + 0.12f * aBass);
            Vec4 col(base.x * 1.25f, base.y * 1.25f, base.z * 1.25f, alpha);
            addLineVert(a0, col, Vec2(-1.0f, 0.0f)); addLineVert(a1, col, Vec2(1.0f, 0.0f)); addLineVert(b0, col, Vec2(-1.0f, 1.0f));
            addLineVert(a1, col, Vec2(1.0f, 0.0f)); addLineVert(b1, col, Vec2(1.0f, 1.0f)); addLineVert(b0, col, Vec2(-1.0f, 1.0f));
        }
        blossomVertOffset = lineVertCount;
        for (const auto& bl : tree.blossoms) {
            if (bl.birth > birthLim + 3.0f) continue;
            if (lineVertCount + 6 > static_cast<uint32_t>(kMaxLineVerts)) break;
            float size = bl.size * viewH * (1.15f + 0.22f * std::sin(T * (1.8f + 2.0f * aHigh) + bl.hue * 20.0f))
                       * (1.0f + 0.60f * aHigh + 0.18f * aBass);
            Vec3 c(bl.p.x * viewH, bl.p.y * viewH, zPlane + 0.01f);
            Vec3 colr = palCycColor(bl.hue + 0.04f * T * 0.3f + 0.10f * aMid);
            if (st.effect == 16) colr = colr * 0.80f + Vec3(1.0f, 0.78f, 0.36f) * (0.26f + 0.16f * aHigh);
            float alpha = (0.58f + 0.34f * bl.sparkle) * env * (0.8f + 0.2f * std::sin(T * 2.4f + bl.hue * 30.0f)) * (st.effect == 16 ? 0.78f : 0.95f)
                        * (0.86f + 0.28f * aHigh + 0.12f * aBass);
            Vec4 col(colr.x * 1.5f, colr.y * 1.5f, colr.z * 1.5f, alpha);
            Vec3 p0(c.x - size, c.y - size, c.z), p1(c.x + size, c.y - size, c.z), p2(c.x - size, c.y + size, c.z), p3(c.x + size, c.y + size, c.z);
            addLineVert(p0, col, Vec2(-1, -1)); addLineVert(p1, col, Vec2(1, -1)); addLineVert(p2, col, Vec2(-1, 1));
            addLineVert(p2, col, Vec2(-1, 1)); addLineVert(p1, col, Vec2(1, -1)); addLineVert(p3, col, Vec2(1, 1));
        }
        blossomVertCount = lineVertCount - blossomVertOffset;
    }

    // -----------------------------------------------------------------------
    // Gaussian splats (G.6) — CPU projection + back-to-front sort per view
    // -----------------------------------------------------------------------
    void prepareSplatWorld() {
        splatWorld.clear();
        const float T = st.simT;
        const float beat = st.beatPulse;
        const float aBass = audioCurve(st.audioBass);
        const float aMid = audioCurve(st.audioMid);
        const float aHigh = audioCurve(st.audioTreble);
        const float aLevel = audioCurve(st.audioLevel);
        Vec3 center(0.0f, 0.02f, -3.35f);
        float rotZ = 0.24f * std::sin(T * 0.22f + 0.4f) + 0.05f * T * (1.0f + 0.60f * aMid) + 0.35f * aMid;
        float tiltX = 0.20f * std::sin(T * 0.17f) + 0.22f * aMid * std::sin(T * 0.7f);
        float tiltY = 0.15f * std::cos(T * 0.19f) + 0.18f * aHigh * std::cos(T * 0.6f);
        float scale = 1.08f * (1.0f + 0.035f * std::sin(T * 0.8f) + 0.045f * (beat - 0.5f)) * (1.0f + 0.16f * aBass + 0.05f * aHigh);
        Mat4 R = mat4RotZ(rotZ) * mat4RotX(tiltX) * mat4RotY(tiltY);
        auto xf = [&](const Vec3& v) {
            Vec4 r = R * Vec4(v * scale, 0.0f);
            return Vec3(r.x, r.y, r.z);
        };
        splatWorld.reserve(rosette.splats.size());
        for (const auto& s : rosette.splats) {
            SplatInstance si{};
            Vec4 pw = R * Vec4(s.pos * scale, 1.0f);
            Vec3 up = xf(s.axisU), vp = xf(s.axisV);
            Vec3 col = palColor(clampf(s.hue + 0.16f * aMid, 0.0f, 1.0f));
            float glow = s.glow * (0.9f + 0.25f * beat) * (1.0f + 0.26f * aHigh + 0.10f * aBass);
            si.pos[0] = center.x + pw.x; si.pos[1] = center.y + pw.y; si.pos[2] = center.z + pw.z;
            si.pos[3] = s.opacity * (0.86f + 0.24f * aLevel);
            si.color[0] = col.x * 1.35f; si.color[1] = col.y * 1.35f; si.color[2] = col.z * 1.35f; si.color[3] = 1.0f;
            si.axisU[0] = up.x; si.axisU[1] = up.y; si.axisU[2] = up.z; si.axisU[3] = glow;
            si.axisV[0] = vp.x; si.axisV[1] = vp.y; si.axisV[2] = vp.z; si.axisV[3] = s.emissive;
            splatWorld.push_back(si);
        }
    }

    void sortSplatsForView(int slot, const Vec3& forward) {
        if (slot < 0 || slot >= kMaxViews) return;
        size_t n = std::min(splatWorld.size(), static_cast<size_t>(kMaxSplats));
        splatOrder.resize(n); splatDepth.resize(n);
        for (size_t i = 0; i < n; ++i) {
            splatOrder[i] = static_cast<uint32_t>(i);
            splatDepth[i] = splatWorld[i].pos[0] * forward.x + splatWorld[i].pos[1] * forward.y + splatWorld[i].pos[2] * forward.z;
        }
        std::sort(splatOrder.begin(), splatOrder.end(), [&](uint32_t a, uint32_t b) { return splatDepth[a] > splatDepth[b]; });
        SplatInstance* dst = splatMapped + static_cast<size_t>(slot) * kMaxSplats;
        for (size_t i = 0; i < n; ++i) dst[i] = splatWorld[splatOrder[i]];
        splatCounts[slot] = static_cast<uint32_t>(n);
    }

    // =======================================================================
    // Per-frame simulation / camera / UBO update
    // =======================================================================
    void startPaletteTransition(int idx) {
        idx = ((idx % kNumPalettes) + kNumPalettes) % kNumPalettes;
        for (int i = 0; i < 5; ++i) {
            for (int c = 0; c < 4; ++c) {
                st.palFrom[i][c] = st.palette[i][c];
                st.palTo[i][c] = kPalettes[idx][i][c];
            }
        }
        st.paletteTarget = idx;
        st.paletteIndex = idx;
        st.paletteBlend = 0.0f;
    }

    void updatePalette(float dt) {
        int req = pendingPalette.exchange(-1);
        if (req >= 0) {
            if (req != st.paletteTarget || st.paletteBlend >= 1.0f) startPaletteTransition(req);
        }
        int beatCount = static_cast<int>(st.simTime * 2.0 / 8.0);
        if (st.autoPalette) {
            if (beatCount != st.lastAutoBeat) {
                if (st.lastAutoBeat != -1000) startPaletteTransition(st.paletteTarget + 1);
                st.lastAutoBeat = beatCount;
            }
        } else {
            st.lastAutoBeat = beatCount;
        }
        if (st.paletteBlend < 1.0f) {
            st.paletteBlend = std::min(1.0f, st.paletteBlend + dt / 0.85f);
            float f = st.paletteBlend;
            f = f * f * (3.0f - 2.0f * f);
            for (int i = 0; i < 5; ++i)
                for (int c = 0; c < 4; ++c)
                    st.palette[i][c] = st.palFrom[i][c] + (st.palTo[i][c] - st.palFrom[i][c]) * f;
        }
    }

    void updateAudioInput(float dt) {
        float in[5];
        double stamp;
        {
            std::lock_guard<std::mutex> lk(audioMutex);
            std::memcpy(in, audioIn, sizeof(in));
            stamp = audioStamp;
        }
        const double now = std::chrono::duration<double>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        const bool fresh = (now - stamp) < 0.75;
        const float sum = in[0] + in[1] + in[2] + in[3] + in[4];
        const bool on = fresh && sum > 0.004f;
        st.audioOn = on;
        if (!on) {
            st.audioLevel = st.audioBass = st.audioMid = st.audioTreble = st.audioBeat = 0.0f;
            return;
        }
        auto clamp01 = [](float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };
        const float k = 1.0f - std::exp(-dt * 24.0f);
        st.audioLevel += (clamp01(in[0]) - st.audioLevel) * k;
        st.audioBass += (clamp01(in[1]) - st.audioBass) * k;
        st.audioMid += (clamp01(in[2]) - st.audioMid) * k;
        st.audioTreble += (clamp01(in[3]) - st.audioTreble) * k;
        // Beat pulse follows the analyser's onset envelope, with bass weight for dense mixes.
        const float beat = std::max(clamp01(in[4]), st.audioBass * 0.72f);
        st.audioBeat += (beat - st.audioBeat) * (beat > st.audioBeat ? 0.75f : 0.25f);
        st.audioBeat = clamp01(st.audioBeat);
        st.beatPulse = clampf(0.14f + 0.86f * std::max(clamp01(in[4]), st.audioBass * 0.80f), 0.0f, 1.0f);
    }

    // ---- VR optical alignment ----
    // Each eye's image must be centred on the viewer lens, which sits at +/- IPD/2 from the
    // screen centre. On most phones the screen half centres are much farther apart than the
    // lenses, which would make the two eye images diverge and prevent binocular fusion.
    // Return the inward shift (fraction of one eye half-width) needed to align the optical
    // centre of each eye with the lens; 0 when physical display dimensions are unknown.
    float computeEyeCenterShift() const {
        float dpi = displayDpi.load(std::memory_order_relaxed);
        if (!(dpi > 60.0f) || dpi > 1200.0f || extent.width == 0) return 0.0f;
        float ipdPx = kLensIpd * 39.3700787f * dpi; // metres -> inches -> pixels
        float shift = 0.5f - ipdPx / static_cast<float>(extent.width);
        return clampf(shift, -0.15f, 0.15f);
    }

    // ---- world-space 3D menu panel ----
    void anchorMenuPose() {
        Vec3 fwd = normalize(st.baseCam.fwd);
        Vec3 right = normalize(st.baseCam.right);
        Vec3 up = normalize(cross(right, fwd));
        right = normalize(cross(fwd, up));
        bool vr = (st.outputMode == kOutputVR);
        float tanHalf = std::tan((vr ? kVrFovY : kFlatFovY) * 0.5f);
        float halfH = kMenuDistance * tanHalf * kMenuFill;
        float halfW = halfH * (static_cast<float>(kMenuW) / static_cast<float>(kMenuH));
        st.menuCenter = fwd * kMenuDistance;
        st.menuRight = right;
        st.menuUp = up;
        st.menuNormal = fwd * -1.0f;
        st.menuHalfW = halfW;
        st.menuHalfH = halfH;
    }

    void updateMenu(float dt) {
        (void)dt;
        bool reqVis = false, reqRecenter = false;
        {
            std::lock_guard<std::mutex> lk(menuStateMutex);
            reqVis = menuReqVisible;
            if (menuReqRecenter) { reqRecenter = true; menuReqRecenter = false; }
        }
        if (!reqVis) {
            st.menuVisible = false;
        } else {
            if (!st.menuVisible || reqRecenter || st.menuAnchoredMode != st.outputMode) {
                anchorMenuPose();
                st.menuAnchoredMode = st.outputMode;
            }
            st.menuVisible = true;
        }

        MenuPickState ps;
        ps.vr = (st.outputMode == kOutputVR);
        ps.valid = st.menuVisible && (st.outputMode == kOutputFlat || ps.vr)
                && extent.width > 0 && extent.height > 0;
        ps.swapW = extent.width;
        ps.swapH = extent.height;
        ps.eyeW = eyeW;
        ps.sceneH = sceneH;
        ps.lensK = st.lensK;
        CameraBasis c = st.baseCam;
        c.right = normalize(cross(c.fwd, c.up));
        c.up = normalize(cross(c.right, c.fwd));
        c.fwd = normalize(c.fwd);
        ps.camRight = c.right; ps.camUp = c.up; ps.camFwd = c.fwd;
        ps.center = st.menuCenter; ps.right = st.menuRight; ps.up = st.menuUp; ps.normal = st.menuNormal;
        ps.halfW = st.menuHalfW; ps.halfH = st.menuHalfH;
        ps.eyeShift = computeEyeCenterShift();

        float hit[4] = {0, 0, 0, 0};
        if (ps.valid) {
            // VR gaze ray = current head/base forward from the viewer origin.
            const Vec3 dir = c.fwd;
            const float denom = dot(dir, ps.normal);
            if (denom < -1e-4f) {
                const float t = dot(ps.center, ps.normal) / denom;
                if (t > 0.0f) {
                    const Vec3 pt = dir * t;
                    const Vec3 local = pt - ps.center;
                    const float u = dot(local, ps.right) / std::max(1e-4f, ps.halfW);
                    const float v = dot(local, ps.up) / std::max(1e-4f, ps.halfH);
                    if (u >= -1.0f && u <= 1.0f && v >= -1.0f && v <= 1.0f) {
                        hit[0] = (u * 0.5f + 0.5f) * static_cast<float>(kMenuW);
                        hit[1] = (0.5f - v * 0.5f) * static_cast<float>(kMenuH);
                        hit[2] = 1.0f;
                    }
                }
            }
        }
        {
            std::lock_guard<std::mutex> lk(menuStateMutex);
            menuPick = ps;
            std::memcpy(menuHitOut, hit, sizeof(hit));
        }
    }

    bool pickMenuState(float sx, float sy, float* out) {
        if (!out) return false;
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        MenuPickState ps;
        {
            std::lock_guard<std::mutex> lk(menuStateMutex);
            ps = menuPick;
        }
        if (!ps.valid) return false;
        float ndcX, ndcY;
        Vec3 ro(0.0f, 0.0f, 0.0f);
        float engineAspect = static_cast<float>(ps.eyeW) / static_cast<float>(std::max(1, ps.sceneH));
        if (ps.vr) {
            float eye = sx < 0.5f ? 0.0f : 1.0f;
            float localX = clampf((sx - eye * 0.5f) * 2.0f, 0.0f, 1.0f);
            float localY = clampf(sy, 0.0f, 1.0f);
            // Undo the per-eye optical-centre shift applied in post.frag before the lens warp.
            localX = clampf(localX + (eye < 0.5f ? -ps.eyeShift : ps.eyeShift), 0.0f, 1.0f);
            float k = ps.lensK;
            float cx = (localX - 0.5f) * 2.0f * engineAspect;
            float cy = (localY - 0.5f) * 2.0f;
            float r2 = cx * cx + cy * cy;
            float f = 1.0f + k * r2 + 0.30f * k * k * r2 * r2;
            float gx = (cx * f) / (2.0f * engineAspect) + 0.5f;
            float gy = (cy * f) / 2.0f + 0.5f;
            ndcX = gx * 2.0f - 1.0f;
            ndcY = 1.0f - gy * 2.0f;
            ro = ps.camRight * ((eye < 0.5f ? -0.5f : 0.5f) * kIpd);
        } else {
            ndcX = sx * 2.0f - 1.0f;
            ndcY = 1.0f - sy * 2.0f;
        }
        float aspect = engineAspect;
        float tanHalf = std::tan((ps.vr ? kVrFovY : kFlatFovY) * 0.5f);
        Vec3 rd = normalize(ps.camFwd + ps.camRight * (ndcX * aspect * tanHalf) + ps.camUp * (ndcY * tanHalf));
        float denom = dot(rd, ps.normal);
        if (denom > -1e-4f) return false;
        float t = dot(ps.center - ro, ps.normal) / denom;
        if (t <= 0.0f) return false;
        Vec3 pt = ro + rd * t;
        Vec3 local = pt - ps.center;
        float u = dot(local, ps.right) / std::max(1e-4f, ps.halfW);
        float v = dot(local, ps.up) / std::max(1e-4f, ps.halfH);
        if (u < -1.0f || u > 1.0f || v < -1.0f || v > 1.0f) return false;
        out[0] = (u * 0.5f + 0.5f) * static_cast<float>(kMenuW);
        out[1] = (0.5f - v * 0.5f) * static_cast<float>(kMenuH);
        out[2] = 1.0f;
        return true;
    }

    void updateSensorsAndInput(float dt) {
        updateAudioInput(dt);
        // ---- pointer events
        {
            std::deque<PointerEvent> events;
            { std::lock_guard<std::mutex> lk(inputMutex); events.swap(pointerEvents); }
            for (const auto& ev : events) {
                st.ptrX = clampf(ev.x, 0.0f, 1.0f);
                st.ptrY = clampf(ev.y, 0.0f, 1.0f);
                if (ev.action == 1) {
                    st.touchDown = true;
                    st.energies[0] = std::min(1.0f, st.energies[0] + 0.025f);
                    st.energies[3] = std::min(1.0f, st.energies[3] + 0.045f);
                } else if (ev.action == 2) {
                    st.touchDown = false;
                } else if (ev.action == 0) {
                    st.dragDX = ev.dx; st.dragDY = ev.dy;
                    if (st.touchDown && (std::fabs(ev.dx) + std::fabs(ev.dy) > 1e-5f)) {
                        st.yawOffset -= ev.dx * 2.6f;
                        st.pitchOffset -= ev.dy * 1.9f;
                        st.pitchOffset = clampf(st.pitchOffset, -1.35f, 1.35f);
                    }
                }
            }
        }
        if (resetViewRequested.exchange(false)) {
            st.yawOffset = 0.0f; st.pitchOffset = 0.0f;
            st.energies[0] = 0.22f; st.energies[1] = 0.22f; st.energies[2] = 0.45f; st.energies[3] = 0.25f;
            st.reversal = 0.0f; st.havePrevMotion = false;
            st.dragDX = 0.0f; st.dragDY = 0.0f;
            if (st.sensorsOn && st.haveSensor) { st.smoothBasis = st.targetBasis; st.baseCam = st.smoothBasis; }
            st.ptrX = 0.5f; st.ptrY = 0.5f;
        }
        if (resetCameraRequested.exchange(false)) {
            // Screen-tap recenter: clears drag look offsets and snaps back to the latest
            // sensor forward direction without disturbing energy buffers or nozzle input.
            st.yawOffset = 0.0f; st.pitchOffset = 0.0f;
            st.dragDX = 0.0f; st.dragDY = 0.0f;
            if (st.sensorsOn && st.haveSensor) { st.smoothBasis = st.targetBasis; st.baseCam = st.smoothBasis; }
            else if (!st.haveSensor) { st.baseCam = CameraBasis{}; }
            st.ptrX = 0.5f; st.ptrY = 0.5f;
        }

        // ---- sensors
        float rot[9], gyro[3], accel[3], linear[3]; uint32_t seq = 0;
        {
            std::lock_guard<std::mutex> lk(sensorMutex);
            std::memcpy(rot, sensorRot, sizeof(rot));
            std::memcpy(gyro, sensorGyro, sizeof(gyro));
            std::memcpy(accel, sensorAccel, sizeof(accel));
            std::memcpy(linear, sensorLinear, sizeof(linear));
            seq = sensorSeq;
        }
        float gMag = 0.0f, lMag = 0.0f;
        if (st.sensorsOn && seq > 0) {
            // Columns of the Android rotation matrix are the screen axes in world space.
            Vec3 c0(rot[0], rot[3], rot[6]);
            Vec3 c1(rot[1], rot[4], rot[7]);
            Vec3 c2(rot[2], rot[5], rot[8]);
            CameraBasis raw;
            raw.right = normalize(c0);
            // Screen +Y is camera up, screen +Z points out of the screen, so forward = -C2.
            // Right-handed basis: right x forward = up, up x right = forward.
            raw.up = normalize(c1 - raw.right * dot(c1, raw.right));
            raw.fwd = normalize(cross(raw.up, raw.right));
            raw.up = normalize(cross(raw.right, raw.fwd));
            (void)c2;
            if (!st.haveSensor) {
                // Align the raw sensor world so the startup view faces the scene stage at -Z
                // with +Y up. All geometry lives in this aligned world frame.
                st.alignRight = raw.right;
                st.alignUp = raw.up;
                st.alignFwd = raw.fwd;
                st.targetBasis = CameraBasis{};
                st.smoothBasis = CameraBasis{};
                st.haveSensor = true;
            } else {
                auto toAligned = [&](const Vec3& v) {
                    return Vec3(dot(v, st.alignRight), dot(v, st.alignUp), -dot(v, st.alignFwd));
                };
                CameraBasis tb;
                tb.right = normalize(toAligned(raw.right));
                tb.up = normalize(toAligned(raw.up));
                tb.fwd = normalize(toAligned(raw.fwd));
                // Guard against the gimbal region (looking straight up/down): re-orthonormalize.
                tb.fwd = normalize(cross(tb.up, tb.right));
                tb.up = normalize(cross(tb.right, tb.fwd));
                st.targetBasis = tb;
                float k = 1.0f - std::exp(-dt * 14.0f);
                st.smoothBasis.right = normalize(st.smoothBasis.right + (tb.right - st.smoothBasis.right) * k);
                st.smoothBasis.up = normalize(st.smoothBasis.up + (tb.up - st.smoothBasis.up) * k);
                st.smoothBasis.fwd = normalize(cross(st.smoothBasis.up, st.smoothBasis.right));
                st.smoothBasis.up = normalize(cross(st.smoothBasis.right, st.smoothBasis.fwd));
            }
            gMag = std::sqrt(gyro[0] * gyro[0] + gyro[1] * gyro[1] + gyro[2] * gyro[2]);
            float lin = std::sqrt(linear[0] * linear[0] + linear[1] * linear[1] + linear[2] * linear[2]);
            float aMag = std::sqrt(accel[0] * accel[0] + accel[1] * accel[1] + accel[2] * accel[2]);
            lMag = lin + std::max(0.0f, aMag - 10.6f) * 0.9f;
            // Reversal detector for Mass energy (sign flip of motion direction).
            float dotG = gyro[0] * st.prevGyro[0] + gyro[1] * st.prevGyro[1] + gyro[2] * st.prevGyro[2];
            float dotL = linear[0] * st.prevLin[0] + linear[1] * st.prevLin[1] + linear[2] * st.prevLin[2];
            if (st.havePrevMotion) {
                if (dotG < -0.04f) st.reversal = std::min(1.0f, st.reversal + std::min(1.5f, -dotG * 1.8f));
                if (dotL < -0.5f) st.reversal = std::min(1.0f, st.reversal + 0.35f);
            }
            st.prevGyro[0] = gyro[0]; st.prevGyro[1] = gyro[1]; st.prevGyro[2] = gyro[2];
            st.prevLin[0] = linear[0]; st.prevLin[1] = linear[1]; st.prevLin[2] = linear[2];
            st.havePrevMotion = true;
            st.gyroJerk = std::fabs(gMag - st.gyroMagSm);
        } else {
            st.gyroJerk = 0.0f;
        }
        float sm = 1.0f - std::exp(-dt * 7.0f);
        st.gyroMag = gMag; st.linAcc = lMag;
        st.gyroMagSm += (gMag - st.gyroMagSm) * sm;
        st.linAccSm += (lMag - st.linAccSm) * sm;
        st.touchSm += ((st.touchDown ? 1.0f : 0.0f) - st.touchSm) * (1.0f - std::exp(-dt * 9.0f));

        // ---- derived motion values
        float gyroC = clampf(st.gyroMagSm / 3.0f, 0.0f, 1.0f);
        float linC = clampf(st.linAccSm / 8.0f, 0.0f, 1.0f);
        float dragC = clampf((std::fabs(st.dragDX) + std::fabs(st.dragDY)) * 30.0f, 0.0f, 1.0f);
        float vRaw = 0.62f * gyroC + 0.55f * linC + 0.30f * st.touchDown + 0.22f * dragC;
        st.V = clampf(0.05f + vRaw * st.motionGain + (st.audioOn ? 0.28f * st.audioLevel : 0.0f), 0.0f, 1.0f);
        // Decay instantaneous drag and touch contributions.
        st.dragDX *= std::exp(-dt * 10.0f); st.dragDY *= std::exp(-dt * 10.0f);
        st.reversal *= std::exp(-dt * 1.7f);

        // ---- Alchemy energy buffers (Heat / Mass / Flow / Light)
        // Alchemy energy buffers: idle values stay low; motion, reversal and touch fill them.
        float smoothness = 1.0f / (1.0f + st.gyroJerk * 9.0f);
        st.energies[0] = clampf(st.energies[0] + (0.010f + 0.48f * st.V + 0.32f * st.touchDown) * dt * 0.55f, 0.0f, 1.0f);
        st.energies[0] *= std::exp(-0.12f * dt);
        st.energies[1] = clampf(st.energies[1] + (0.005f + 1.55f * st.reversal + 0.12f * linC) * dt, 0.0f, 1.0f);
        st.energies[1] *= std::exp(-0.14f * dt);
        st.energies[2] = clampf(st.energies[2] + (0.006f + 0.20f * smoothness * st.V + 0.035f * (1.0f - smoothness) * st.V) * dt, 0.0f, 1.0f);
        st.energies[2] *= std::exp(-0.11f * dt);
        st.energies[3] = clampf(st.energies[3] + (0.006f + 0.75f * st.touchSm + 0.13f * st.V + 0.05f * st.beatPulse * (0.3f + st.touchDown)) * dt, 0.0f, 1.0f);
        st.energies[3] *= std::exp(-0.13f * dt);
        if (st.audioOn) {
            const float lvl = st.audioLevel, bass = st.audioBass, mid = st.audioMid, hi = st.audioTreble, beat = st.audioBeat;
            // Keep the Alchemy buffers dynamic under music instead of pinning them at 1.0:
            // energetic drops push toward the top, quieter passages let them breathe down.
            st.energies[0] = clampf(st.energies[0] + (0.008f + 0.090f * bass * (0.35f + 0.65f * lvl) + 0.045f * beat) * dt, 0.0f, 1.0f);
            st.energies[1] = clampf(st.energies[1] + (0.006f + 0.075f * beat + 0.060f * mid) * dt, 0.0f, 1.0f);
            st.energies[2] = clampf(st.energies[2] + (0.006f + 0.075f * mid + 0.050f * hi + 0.028f * lvl) * dt, 0.0f, 1.0f);
            st.energies[3] = clampf(st.energies[3] + (0.006f + 0.085f * hi + 0.048f * lvl + 0.045f * beat) * dt, 0.0f, 1.0f);
        }

        // ---- Control Signals A/A1-A3 and BPM-locked MOD LFOs
        float beatPhase = st.beatPhase;
        float mod = 0.5f + 0.5f * std::sin(kTau * fractf(st.simT * 2.0f / 4.0f));
        float mod1 = 0.5f + 0.5f * std::sin(kTau * fractf(st.simT * 2.0f / 8.0f));
        float mod2 = 1.0f - mod1;
        float mod3 = 0.5f + 0.5f * std::sin(kTau * fractf(st.simT * 2.0f / 16.0f) + 0.6f);
        st.signals2[0] = mod; st.signals2[1] = mod1; st.signals2[2] = mod2; st.signals2[3] = mod3;
        st.signals[0] = clampf(0.24f + 0.42f * st.V + 0.30f * st.beatPulse + 0.12f * mod, 0.0f, 1.0f);
        st.signals[1] = clampf(0.16f + 0.58f * st.beatPulse + 0.25f * st.energies[0] + 0.14f * linC, 0.0f, 1.0f);
        st.signals[2] = clampf(0.22f + 0.48f * mod + 0.26f * st.energies[2], 0.0f, 1.0f);
        st.signals[3] = clampf(0.18f + 0.46f * mod3 + 0.30f * st.energies[3] + 0.12f * gyroC, 0.0f, 1.0f);
        if (st.audioOn) {
            const float lvl = st.audioLevel, bass = st.audioBass, mid = st.audioMid, hi = st.audioTreble, beat = st.audioBeat;
            // Audio-driven control signals & MOD sources override the synthesised LFO mix.
            st.signals2[0] = clampf(0.15f + 0.85f * mid, 0.0f, 1.0f);
            st.signals2[1] = clampf(0.15f + 0.85f * bass, 0.0f, 1.0f);
            st.signals2[2] = clampf(0.15f + 0.85f * hi, 0.0f, 1.0f);
            st.signals2[3] = clampf(0.15f + 0.85f * lvl, 0.0f, 1.0f);
            // Keep A (bloom intensity) musical without saturating into a white-out at loud passages.
            st.signals[0] = clampf(0.10f + 0.30f * lvl + 0.25f * bass + 0.08f * st.V, 0.0f, 1.0f);
            st.signals[1] = clampf(0.12f + 0.60f * beat + 0.22f * bass, 0.0f, 1.0f);
            st.signals[2] = clampf(0.12f + 0.50f * mid + 0.22f * lvl + 0.06f * st.V, 0.0f, 1.0f);
            st.signals[3] = clampf(0.12f + 0.55f * hi + 0.20f * lvl + 0.14f * beat, 0.0f, 1.0f);
        }

        // ---- compose camera basis (sensor basis + drag yaw/pitch)
        CameraBasis cam = st.haveSensor && st.sensorsOn ? st.smoothBasis : CameraBasis{};
        if (st.sensorsOn && st.haveSensor) cam = st.smoothBasis;
        else if (!st.haveSensor) cam = CameraBasis{}; // fallback: right +X, up +Y, fwd -Z
        // If sensors are disabled after being enabled, keep last smooth orientation.
        if (!st.sensorsOn && st.haveSensor) cam = st.smoothBasis;
        // The aligned camera world has +Y as the startup screen-up direction.
        Vec3 yawAxis(0.0f, 1.0f, 0.0f);
        if (std::fabs(st.yawOffset) > 1e-5f) {
            cam.right = normalize(rotateAxis(cam.right, yawAxis, st.yawOffset));
            cam.up = normalize(rotateAxis(cam.up, yawAxis, st.yawOffset));
            cam.fwd = normalize(rotateAxis(cam.fwd, yawAxis, st.yawOffset));
            cam.fwd = normalize(cross(cam.up, cam.right));
            cam.up = normalize(cross(cam.right, cam.fwd));
        }
        if (std::fabs(st.pitchOffset) > 1e-5f) {
            cam.fwd = normalize(rotateAxis(cam.fwd, cam.right, st.pitchOffset));
            cam.up = normalize(cross(cam.right, cam.fwd));
        }
        st.baseCam = cam;
        (void)beatPhase;
    }

    void stepSimulations(float dt) {
        rdDirty = false; trailDirty = false;
        const int e = st.effect;
        if (e == 8 || e == 16) {
            int sub = static_cast<int>(std::round(2.5f * st.timeDilation));
            const float aB = audioCurve(st.audioBass);
            const float aH = audioCurve(st.audioTreble);
            float feed = 0.0545f + 0.005f * std::sin(st.simT * 0.13f) + 0.005f * (st.signals[2] - 0.5f) + 0.004f * st.V
                       + 0.006f * aB - 0.002f * aH;
            float kill = 0.0620f + 0.0012f * std::sin(st.simT * 0.17f) + 0.0008f * (st.signals[3] - 0.5f)
                       + 0.0025f * aH - 0.0020f * aB;
            rd.step(std::clamp(sub, 0, 5), feed, kill);
            std::memcpy(simStagingMapped[0], rd.pixels(), GrayScott::texSize());
            rdDirty = true;
        }
        if (e == 11 || e == 16) {
            phy.step(2, clampf(st.timeDilation, 0.0f, 2.0f));
            std::memcpy(simStagingMapped[1], phy.pixels(), Physarum::texSize());
            trailDirty = true;
        }
        (void)dt;
    }

    Ubo makeSharedUbo() {
        Ubo u{};
        u.camRight = Vec4(1, 0, 0, st.simT);
        u.camUp = Vec4(0, 1, 0, 1);
        u.camFwd = Vec4(0, 0, -1, 0.7f);
        u.camPos = Vec4(0, 0, 0, st.realT);
        u.resolution = Vec4(static_cast<float>(eyeW), static_cast<float>(sceneH), 1.0f, static_cast<float>(st.outputMode));
        for (int i = 0; i < 5; ++i) u.palette[i] = Vec4(st.palette[i][0], st.palette[i][1], st.palette[i][2], 1.0f);
        u.signals = Vec4(st.signals[0], st.signals[1], st.signals[2], st.signals[3]);
        u.signals2 = Vec4(st.signals2[0], st.signals2[1], st.signals2[2], st.signals2[3]);
        u.motion = Vec4(st.gyroMagSm, st.linAccSm, st.V, st.touchDown ? 1.0f : 0.0f);
        u.pointer = Vec4(st.ptrX, st.ptrY, st.dragDX, st.dragDY);
        u.energies = Vec4(st.energies[0], st.energies[1], st.energies[2], st.energies[3]);
        u.fx = Vec4(static_cast<float>(st.effect), st.simT, st.beatPulse, st.timeDilation);
        u.fx2 = Vec4(0, 1, 0, 0);
        u.style = Vec4(0, 0, 0, 0);
        u.misc = Vec4(st.paletteBlend, st.motionGain, st.sensorsOn ? 1.0f : 0.0f, 0);
        auto curve = [](float v) {
            v = clampf(v, 0.0f, 1.0f);
            return clampf(std::pow(v, 0.65f) * 1.15f, 0.0f, 1.0f);
        };
        u.audio = Vec4(curve(st.audioBass), curve(st.audioMid), curve(st.audioTreble), curve(st.audioLevel));
        u.audio2 = Vec4(clampf(st.audioBeat, 0.0f, 1.0f), st.audioOn ? 1.0f : 0.0f, 0.0f, 0.0f);
        return u;
    }

    Ubo makeViewUbo(const Ubo& shared, const CameraBasis& cam, const Vec3& eyePos, float fovY, float aspect, int viewIdx, int eye) {
        Ubo u = shared;
        CameraBasis c = cam;
        c.right = normalize(cross(c.fwd, c.up));
        c.up = normalize(cross(c.right, c.fwd));
        Mat4 view = mat4LookAt(eyePos, c.fwd, c.up);
        Mat4 proj = mat4Perspective(fovY, aspect, kNear, kFar);
        u.viewProj = proj * view;
        u.view = view;
        u.camRight = Vec4(c.right, st.simT);
        u.camUp = Vec4(c.up, aspect);
        u.camFwd = Vec4(c.fwd, std::tan(fovY * 0.5f));
        u.camPos = Vec4(eyePos, st.realT);
        u.resolution = Vec4(static_cast<float>(eyeW), static_cast<float>(sceneH), aspect, static_cast<float>(st.outputMode));
        u.fx2 = Vec4(static_cast<float>(viewIdx), aspect, static_cast<float>(eye), 0.0f);
        return u;
    }

    Ubo makePostUbo(const Ubo& shared, bool cubeMode) {
        Ubo p = shared;
        const CameraBasis& cam = st.baseCam;
        CameraBasis c = cam;
        c.right = normalize(cross(c.fwd, c.up));
        c.up = normalize(cross(c.right, c.fwd));
        float swapAspect = static_cast<float>(extent.width) / static_cast<float>(std::max(1u, extent.height));
        p.viewProj = Mat4::identity();
        p.view = Mat4::identity();
        p.camRight = Vec4(c.right, st.simT);
        p.camUp = Vec4(c.up, 0.0f);
        p.camFwd = Vec4(c.fwd, 0.0f);
        p.camPos = Vec4(0, 0, 0, st.realT);
        p.resolution = Vec4(static_cast<float>(extent.width), static_cast<float>(extent.height), swapAspect, static_cast<float>(st.outputMode));
        for (int i = 0; i < 5; ++i) p.palette[i] = Vec4(st.palette[i][0], st.palette[i][1], st.palette[i][2], 1.0f);
        p.signals = Vec4(st.bloom, 0.0f, st.faderWhite, 1.0f); // w = vignette/grain strength
        p.pointer = Vec4(st.exposure, (st.ptrX - 0.5f) * 0.6f + (st.ptrY - 0.5f) * 0.3f, 0.0f, 0.0f);
        p.fx = Vec4(static_cast<float>(st.effect), st.simT, st.beatPulse, st.timeDilation);
        p.fx2 = Vec4(static_cast<float>(extent.width), static_cast<float>(extent.height),
                     static_cast<float>(eyeW) / static_cast<float>(std::max(1, sceneH)), st.lensK);
        p.style = Vec4(st.mirrorOpacity, st.depthOpacity, st.lutAlpha, st.faderAlpha);
        p.misc = Vec4(st.mirrorX, st.mirrorY, st.lutSelect, st.bloomThreshold);
        bool vr = (st.outputMode == kOutputVR);
        bool menuActive = st.menuVisible && !cubeMode && (st.outputMode == kOutputFlat || vr);
        // The 3D panel ray must use the same projection aspect as the scene camera
        // (eye render target aspect), which is what the post shader's scene UV maps through.
        float menuAspect = static_cast<float>(eyeW) / static_cast<float>(std::max(1, sceneH));
        float menuTanHalf = std::tan((vr ? kVrFovY : kFlatFovY) * 0.5f);
        p.menuCenterW = Vec4(st.menuCenter.x, st.menuCenter.y, st.menuCenter.z, st.menuHalfW);
        p.menuRight = Vec4(st.menuRight.x, st.menuRight.y, st.menuRight.z, st.menuHalfH);
        p.menuUp = Vec4(st.menuUp.x, st.menuUp.y, st.menuUp.z, menuActive ? 1.0f : 0.0f);
        p.menuNormal = Vec4(st.menuNormal.x, st.menuNormal.y, st.menuNormal.z, 1.0f);
        p.menuMisc = Vec4(menuAspect, menuTanHalf, vr ? 1.0f : 0.0f, vr ? computeEyeCenterShift() : 0.0f);
        (void)cubeMode;
        return p;
    }

    void writeUbo(int slot, const Ubo& u) {
        if (slot < 0 || slot >= kUboSlots) return;
        std::memcpy(uboMapped + static_cast<size_t>(slot) * uboStride, &u, sizeof(Ubo));
    }

    // =======================================================================
    // Frame recording
    // =======================================================================
    void setViewport(float x, float y, float w, float h) {
        VkViewport vp{x, y, w, h, 0.0f, 1.0f};
        VkRect2D sc{{static_cast<int32_t>(x), static_cast<int32_t>(y)}, {static_cast<uint32_t>(w), static_cast<uint32_t>(h)}};
        vkCmdSetViewport(cmd, 0, 1, &vp);
        vkCmdSetScissor(cmd, 0, 1, &sc);
    }

    void pushPc(PipeId pipe, VkShaderStageFlags stage, float x, float y, float z, float w) {
        PC4 pc{x, y, z, w};
        vkCmdPushConstants(cmd, pipeLayouts[pipe], stage, 0, sizeof(PC4), &pc);
    }

    void recordMenuTextureUpload() {
        const size_t bytes = static_cast<size_t>(kMenuW) * kMenuH * 4;
        bool hasUpload = false;
        {
            std::lock_guard<std::mutex> lk(menuTexMutex);
            if (pendingMenuTexFlag && pendingMenuTex.size() == bytes) {
                std::memcpy(menuStagingMapped, pendingMenuTex.data(), bytes);
                pendingMenuTexFlag = false;
                hasUpload = true;
            }
        }
        if (!hasUpload) return;
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = menuImg.image; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        b.srcAccessMask = VK_ACCESS_SHADER_READ_BIT; b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &b);
        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = {kMenuW, kMenuH, 1};
        vkCmdCopyBufferToImage(cmd, menuStaging, menuImg.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &b);
        menuImg.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }

    void recordSimUploads() {
        auto upload = [&](const Img& img, VkBuffer staging, VkImageAspectFlags aspect) {
            VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            b.oldLayout = VK_IMAGE_LAYOUT_GENERAL; b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
            b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.image = img.image; b.subresourceRange = {aspect, 0, 1, 0, 1};
            b.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
            b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
            VkBufferImageCopy region{};
            region.imageSubresource = {aspect, 0, 0, 1};
            region.imageExtent = {img.w, img.h, 1};
            vkCmdCopyBufferToImage(cmd, staging, img.image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
            b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                 0, 0, nullptr, 0, nullptr, 1, &b);
        };
        if (rdDirty) upload(rdImg, simStaging[0], VK_IMAGE_ASPECT_COLOR_BIT);
        if (trailDirty) upload(trailImg, simStaging[1], VK_IMAGE_ASPECT_COLOR_BIT);
    }

    void recordSceneDraws(int viewIdx, int uboSlot) {
        const int e = st.effect;

        // 1. Background: equirect Zome sky, or the effect-specialised full-screen stage shader.
        if (e >= 5 && e <= 16) {
            PipeId sp = static_cast<PipeId>(PIPE_STAGE_FIRST + (e - 5));
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[sp]);
            VkDescriptorSet t0 = texDummy;
            if (e == 8 || e == 16) t0 = texRd;
            else if (e == 11) t0 = texTrail;
            VkDescriptorSet t1 = (e == 16) ? texTrail : texDummy;
            VkDescriptorSet sets[3] = {uboSets[uboSlot], t0, t1};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[sp], 0, 3, sets, 0, nullptr);
            vkCmdDraw(cmd, 3, 1, 0, 0);
        } else {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_SKY]);
            VkDescriptorSet sets[2] = {uboSets[uboSlot], texZome};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_SKY], 0, 2, sets, 0, nullptr);
            vkCmdDraw(cmd, 3, 1, 0, 0);
        }

        // 2. Opaque / masked mesh particles.
        if (meshInstances > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_MESH]);
            VkDescriptorSet sets[2] = {uboSets[uboSlot], (e == 8 || e == 16) ? texRd : texDummy};
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_MESH], 0, 2, sets, 0, nullptr);
            pushPc(PIPE_MESH, VK_SHADER_STAGE_FRAGMENT_BIT, (e == 8) ? 1.0f : 0.0f, st.simT, 0.0f, 0.0f);
            VkDeviceSize vOff = 0;
            vkCmdBindVertexBuffers(cmd, 0, 1, &vertexBuf, &vOff);
            vkCmdBindVertexBuffers(cmd, 1, 1, &instanceBuf, &vOff);
            vkCmdBindIndexBuffer(cmd, indexBuf, 0, VK_INDEX_TYPE_UINT32);
            if (petalInstances > 0) {
                vkCmdDrawIndexed(cmd, petalIndexCount, petalInstances, petalIndexOffset, 0, 0);
            }
            if (crystalInstances > 0) {
                vkCmdDrawIndexed(cmd, crystalIndexCount, crystalInstances, crystalIndexOffset, 0, petalInstances);
            }
        }

        // 3. Ribbon particles: pattern textures remapped by Color Story, 1-bit masked alpha.
        float rMask[3]; ribbonMask(rMask);
        bool anyRibbon = false;
        for (int l = 0; l < 3; ++l) if (rMask[l] > 0.001f && ribbonVertCounts[l] > 0) anyRibbon = true;
        if (anyRibbon) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_RIBBON]);
            VkDeviceSize off = 0;
            vkCmdBindVertexBuffers(cmd, 0, 1, &ribbonBuf, &off);
            for (int l = 0; l < 3; ++l) {
                if (rMask[l] <= 0.001f || ribbonVertCounts[l] == 0) continue;
                VkDescriptorSet sets[2] = {uboSets[uboSlot], texPattern[l]};
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_RIBBON], 0, 2, sets, 0, nullptr);
                pushPc(PIPE_RIBBON, VK_SHADER_STAGE_FRAGMENT_BIT, static_cast<float>(l), rMask[l], st.simT, 0.0f);
                vkCmdDraw(cmd, ribbonVertCounts[l], 1, ribbonVertOffsets[l], 0);
            }
        }

        // 4. Gaussian splats (premultiplied alpha, sorted back-to-front).
        if (e == 12 && splatCounts[viewIdx] > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_SPLAT]);
            VkDescriptorSet s0 = uboSets[uboSlot];
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_SPLAT], 0, 1, &s0, 0, nullptr);
            VkDeviceSize spOff = static_cast<VkDeviceSize>(viewIdx) * kMaxSplats * sizeof(SplatInstance);
            vkCmdBindVertexBuffers(cmd, 0, 1, &splatBuf, &spOff);
            vkCmdDraw(cmd, 6, splatCounts[viewIdx], 0, 0);
        }

        // 5. Glowing space-colonisation lines and blossoms (Lumen Roots / capstone).
        if ((e == 10 || e == 16) && lineVertCount > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_GLOWLINE]);
            VkDescriptorSet s0 = uboSets[uboSlot];
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_GLOWLINE], 0, 1, &s0, 0, nullptr);
            VkDeviceSize off = 0;
            vkCmdBindVertexBuffers(cmd, 0, 1, &lineBuf, &off);
            uint32_t branchVerts = blossomVertOffset;
            if (branchVerts > 0) {
                pushPc(PIPE_GLOWLINE, VK_SHADER_STAGE_FRAGMENT_BIT, 0.0f, 0.95f, 0.0f, 0.0f);
                vkCmdDraw(cmd, branchVerts, 1, 0, 0);
            }
            if (blossomVertCount > 0) {
                pushPc(PIPE_GLOWLINE, VK_SHADER_STAGE_FRAGMENT_BIT, 1.0f, 1.25f, 0.0f, 0.0f);
                vkCmdDraw(cmd, blossomVertCount, 1, blossomVertOffset, 0);
            }
        }

        // 6. GPU sprites: 1-bit masked, additive, vertex-shader simulated vector-field particles.
        recordSprites(uboSlot);
    }

    void recordSprites(int uboSlot) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[PIPE_SPRITE]);
        VkDescriptorSet s0 = uboSets[uboSlot];
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[PIPE_SPRITE], 0, 1, &s0, 0, nullptr);
        struct SpriteDraw { int variant; int count; float size; float bright; };
        std::vector<SpriteDraw> draws;
        switch (st.effect) {
            case 0: draws = {{3, 190, 0.95f, 0.95f}, {0, 60, 0.70f, 0.70f}, {2, 90, 0.80f, 0.45f}}; break;
            case 1: draws = {{0, 360, 1.0f, 0.95f}, {5, 190, 0.95f, 0.85f}, {2, 100, 0.80f, 0.40f}}; break;
            case 2: draws = {{5, 220, 0.95f, 0.85f}, {2, 130, 0.80f, 0.45f}, {3, 90, 0.85f, 0.65f}}; break;
            case 3: draws = {{1, 820, 0.9f, 0.95f}, {2, 150, 0.80f, 0.40f}}; break;
            case 4: draws = {{2, 380, 0.9f, 0.60f}, {4, 90, 0.95f, 0.85f}}; break;
            case 5: draws = {{2, 70, 0.80f, 0.45f}, {5, 48, 0.70f, 0.65f}}; break;
            case 6: draws = {{3, 150, 0.95f, 0.85f}, {0, 100, 0.85f, 0.75f}, {1, 200, 0.9f, 0.75f}, {4, 36, 0.85f, 0.80f}}; break;
            case 7: draws = {{2, 80, 0.80f, 0.45f}, {4, 20, 0.70f, 0.65f}}; break;
            case 8: draws = {{4, 32, 0.80f, 0.75f}, {3, 48, 0.70f, 0.65f}}; break;
            case 9: draws = {{4, 14, 0.60f, 0.55f}}; break;
            case 10: draws = {{4, 64, 0.95f, 0.80f}, {2, 80, 0.80f, 0.55f}}; break;
            case 11: draws = {{2, 56, 0.80f, 0.45f}}; break;
            case 12: draws = {{4, 18, 0.60f, 0.60f}}; break;
            case 13: draws = {{2, 70, 0.70f, 0.45f}}; break;
            case 14: draws = {}; break;
            case 15: draws = {}; break;
            case 16: draws = {{4, 56, 0.95f, 0.85f}, {2, 110, 0.80f, 0.50f}, {5, 70, 0.80f, 0.80f}}; break;
            default: break;
        }
        for (const auto& d : draws) {
            pushPc(PIPE_SPRITE, VK_SHADER_STAGE_VERTEX_BIT, static_cast<float>(d.variant), d.size, d.bright, 0.0f);
            vkCmdDraw(cmd, 6, d.count, 0, 0);
        }
    }

    // ---- cube view bases (must match cubeSample in post.frag)
    static void cubeBasis(int face, Vec3& F, Vec3& U) {
        static const Vec3 Fs[6] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        static const Vec3 Us[6] = {{0,1,0},{0,1,0},{0,0,1},{0,0,-1},{0,1,0},{0,1,0}};
        F = Fs[face]; U = Us[face];
    }

    struct FramePlan {
        struct View { int uboSlot; int eye; CameraBasis cam; Vec3 eyePos; float aspect; float fovY; };
        View views[6];
        int viewCount = 1;
        bool cube = false;
        Ubo shared;
        Ubo post;
    };

    void updateFrame(float dt) {
        // --- pick up atomics
        st.timeDilation = clampf(params[P_TIME_DILATION].load(), 0.01f, 2.0f);
        st.motionGain = clampf(params[P_MOTION_GAIN].load(), 0.0f, 2.0f);
        st.bloom = clampf(params[P_BLOOM].load(), 0.0f, 2.5f);
        st.bloomThreshold = clampf(params[P_BLOOM_THRESHOLD].load(), 0.1f, 2.0f);
        st.exposure = clampf(params[P_EXPOSURE].load(), -2.0f, 2.0f);
        st.mirrorOpacity = params[P_MIRROR_ON].load() > 0.5f ? 1.0f : 0.0f;
        st.depthOpacity = params[P_DEPTH_ON].load() > 0.5f ? 1.0f : 0.0f;
        st.lutAlpha = params[P_LUT_ON].load() > 0.5f ? 1.0f : 0.0f;
        st.faderAlpha = clampf(params[P_FADER].load(), 0.0f, 1.0f);
        st.autoPalette = params[P_AUTO_PALETTE].load() > 0.5f;
        st.sensorsOn = params[P_SENSORS_ON].load() > 0.5f;
        st.lensK = clampf(params[P_LENS_K].load(), 0.0f, 0.45f);
        st.mirrorX = clampf(params[P_MIRROR_X].load(), 1.0f, 6.0f);
        st.mirrorY = clampf(params[P_MIRROR_Y].load(), 1.0f, 6.0f);
        st.lutSelect = clampf(params[P_LUT_SELECT].load(), 0.0f, 2.0f);
        st.faderWhite = params[P_FADER_WHITE].load() > 0.5f ? 1.0f : 0.0f;

        int newMode = pendingOutputMode.load();
        if (newMode < 0 || newMode > 3) newMode = kOutputFlat;
        if (newMode != st.outputMode) {
            st.outputMode = newMode;
            forceRecreateScene = true;
        }
        int eff = pendingEffect.load();
        if (eff < 0 || eff >= kNumEffects) eff = 0;
        if (eff != st.effect) {
            LOGI("effect -> %d", eff);
            fpsSm = 0.0f; frameMsSm = 0.0f;
            st.effect = eff;
            st.ptrX = 0.5f; st.ptrY = 0.5f;
            st.dragDX = 0.0f; st.dragDY = 0.0f;
            st.touchDown = false;
            forceRecreateScene = true;
        }

        st.realTime += dt; st.realT = static_cast<float>(st.realTime);
        double dtSim = dt * static_cast<double>(st.timeDilation);
        st.simTime += dtSim; st.simT = static_cast<float>(st.simTime);
        st.beatPhase = fractf(st.simT * 2.0f); // 120 BPM master clock
        st.beatPulse = 0.22f + 0.78f * std::exp(-st.beatPhase * 4.2f);

        // --- simulation uploads & initial states
        updateSensorsAndInput(dt);
        updateMenu(dt);
        updatePalette(dt);
        stepSimulations(dt);

        // --- CPU side geometry for this frame
        buildMeshes();
        buildRibbons();
        buildTreeLines();
        if (st.effect == 12) {
            prepareSplatWorld();
            splatCounts[0] = splatCounts[1] = splatCounts[2] = 0;
            splatCounts[3] = splatCounts[4] = splatCounts[5] = 0;
        }
    }

    void buildFramePlan(FramePlan& plan) {
        plan.cube = (st.outputMode == kOutputEquirect || st.outputMode == kOutputFulldome);
        plan.shared = makeSharedUbo();
        int eff = st.effect;
        if (plan.cube) {
            plan.viewCount = 6;
            for (int f = 0; f < 6; ++f) {
                Vec3 F, U; cubeBasis(f, F, U);
                CameraBasis cb; cb.right = normalize(cross(F, U)); cb.up = U; cb.fwd = F;
                FramePlan::View& vv = plan.views[f];
                vv.uboSlot = f; vv.eye = 0; vv.cam = cb; vv.eyePos = Vec3(0, 0, 0); vv.aspect = 1.0f; vv.fovY = kPi * 0.5f;
                Ubo u = makeViewUbo(plan.shared, cb, Vec3(0, 0, 0), kPi * 0.5f, 1.0f, f, 0);
                writeUbo(f, u);
            }
            if (eff == 12) {
                for (int f = 0; f < 6; ++f) { Vec3 F, U; cubeBasis(f, F, U); sortSplatsForView(f, F); }
            }
            plan.post = makePostUbo(plan.shared, true);
            writeUbo(kPostSlotCube, plan.post);
        } else {
            // Flat / VR
            float aspect = static_cast<float>(eyeW) / static_cast<float>(std::max(1, sceneH));
            CameraBasis cam = st.baseCam;
            cam.right = normalize(cross(cam.fwd, cam.up));
            cam.up = normalize(cross(cam.right, cam.fwd));
            if (st.outputMode == kOutputVR) {
                plan.viewCount = 2;
                for (int eye = 0; eye < 2; ++eye) {
                    Vec3 eyePos = cam.right * ((eye == 0 ? -0.5f : 0.5f) * kIpd);
                    CameraBasis cb = cam;
                    FramePlan::View& vv = plan.views[eye];
                    vv.uboSlot = eye; vv.eye = eye; vv.cam = cb; vv.eyePos = eyePos; vv.aspect = aspect; vv.fovY = kVrFovY;
                    Ubo u = makeViewUbo(plan.shared, cb, eyePos, kVrFovY, aspect, eye, eye);
                    writeUbo(eye, u);
                }
                if (eff == 12) { sortSplatsForView(0, cam.fwd); sortSplatsForView(1, cam.fwd); }
            } else {
                plan.viewCount = 1;
                FramePlan::View& vv = plan.views[0];
                vv.uboSlot = 0; vv.eye = 0; vv.cam = cam; vv.eyePos = Vec3(0, 0, 0); vv.aspect = aspect; vv.fovY = kFlatFovY;
                Ubo u = makeViewUbo(plan.shared, cam, Vec3(0, 0, 0), kFlatFovY, aspect, 0, 0);
                writeUbo(0, u);
                if (eff == 12) sortSplatsForView(0, cam.fwd);
                splatCounts[1] = 0;
            }
            plan.post = makePostUbo(plan.shared, false);
            writeUbo(kPostSlotFlat, plan.post);
        }
    }

    void recordScenePass(const FramePlan& plan) {
        VkClearValue clears[2]{};
        clears[0].color.float32[0] = 0.003f; clears[0].color.float32[1] = 0.003f; clears[0].color.float32[2] = 0.010f; clears[0].color.float32[3] = 1.0f;
        clears[1].depthStencil = {1.0f, 0};
        if (plan.cube) {
            for (int f = 0; f < 6; ++f) {
                VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
                rbi.renderPass = rpScene; rbi.framebuffer = cubeFBs[f];
                rbi.renderArea = {{0, 0}, {static_cast<uint32_t>(cubeSize), static_cast<uint32_t>(cubeSize)}};
                rbi.clearValueCount = 2; rbi.pClearValues = clears;
                vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
                setViewport(0, 0, static_cast<float>(cubeSize), static_cast<float>(cubeSize));
                recordSceneDraws(f, plan.views[f].uboSlot);
                vkCmdEndRenderPass(cmd);
            }
        } else {
            VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
            rbi.renderPass = rpScene; rbi.framebuffer = sceneFB;
            rbi.renderArea = {{0, 0}, {static_cast<uint32_t>(sceneTotalW), static_cast<uint32_t>(sceneH)}};
            rbi.clearValueCount = 2; rbi.pClearValues = clears;
            vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
            for (int v = 0; v < plan.viewCount; ++v) {
                const auto& vv = plan.views[v];
                int x = v * eyeW;
                setViewport(static_cast<float>(x), 0.0f, static_cast<float>(eyeW), static_cast<float>(sceneH));
                recordSceneDraws(v, vv.uboSlot);
            }
            vkCmdEndRenderPass(cmd);
        }
    }

    void recordFullscreenPass(PipeId pipe, VkFramebuffer fb, int w, int h, VkDescriptorSet texSet, float px, float py, float pz, float pw) {
        VkClearValue clear{};
        clear.color.float32[0] = 0; clear.color.float32[1] = 0; clear.color.float32[2] = 0; clear.color.float32[3] = 1;
        VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rbi.renderPass = rpSingle; rbi.framebuffer = fb;
        rbi.renderArea = {{0, 0}, {static_cast<uint32_t>(w), static_cast<uint32_t>(h)}};
        rbi.clearValueCount = 1; rbi.pClearValues = &clear;
        vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
        setViewport(0, 0, static_cast<float>(w), static_cast<float>(h));
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[pipe]);
        VkDescriptorSet sets[2] = {uboSets[0], texSet};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[pipe], 0, 2, sets, 0, nullptr);
        pushPc(pipe, VK_SHADER_STAGE_FRAGMENT_BIT, px, py, pz, pw);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRenderPass(cmd);
    }

    void recordBloom(const FramePlan& plan) {
        // bright pass: scene -> bloom 0 (half resolution)
        recordFullscreenPass(PIPE_BRIGHT, bloomFBs[0], bloomW[0], bloomH[0], texFlatSceneRef(), st.bloomThreshold, 0.38f, 1.0f, 0.0f);
        // blur H: bloom0 -> bloom1
        recordFullscreenPass(PIPE_BLUR, bloomFBs[1], bloomW[1], bloomH[1], texBloomSrc(0), 1.55f / bloomW[1], 0.0f, 0.0f, 0.0f);
        // blur V: bloom1 -> bloom2
        recordFullscreenPass(PIPE_BLUR, bloomFBs[2], bloomW[2], bloomH[2], texBloomSrc(1), 0.0f, 1.55f / bloomH[2], 0.0f, 0.0f);
        // downsample + wide blur H: bloom2 -> bloom3
        recordFullscreenPass(PIPE_BLUR, bloomFBs[3], bloomW[3], bloomH[3], texBloomSrc(2), 1.15f / bloomW[3], 0.75f / bloomH[3], 0.0f, 0.0f);
        // blur H: bloom3 -> bloom4
        recordFullscreenPass(PIPE_BLUR, bloomFBs[4], bloomW[4], bloomH[4], texBloomSrc(3), 1.30f / bloomW[4], 0.0f, 0.0f, 0.0f);
        // blur V: bloom4 -> bloom5
        recordFullscreenPass(PIPE_BLUR, bloomFBs[5], bloomW[5], bloomH[5], texBloomSrc(4), 0.0f, 1.30f / bloomH[5], 0.0f, 0.0f);
        (void)plan;
    }

    // Small helper texture sets for post-sampling bloom images (created lazily per scene target rebuild).
    VkDescriptorSet texSceneSet = VK_NULL_HANDLE;
    VkDescriptorSet texBloomSets[5]{};
    VkDescriptorSet texFlatSceneRef() { return texSceneSet; }
    VkDescriptorSet texBloomSrc(int idx) { return texBloomSets[idx]; }
    void createPassTexSets() {
        freeTexSet(texSceneSet);
        for (int i = 0; i < 5; ++i) freeTexSet(texBloomSets[i]);
        texSceneSet = allocTexSet(); writeTexSet(texSceneSet, sceneColor.view, sampClamp, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        for (int i = 0; i < 5; ++i) {
            texBloomSets[i] = allocTexSet();
            writeTexSet(texBloomSets[i], bloomImgs[i].view, sampClamp, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
    }

    void recordPostPass(uint32_t imageIndex, VkDescriptorSet postSet, PipeId postPipe) {
        VkClearValue clear{};
        clear.color.float32[0] = 0; clear.color.float32[1] = 0; clear.color.float32[2] = 0; clear.color.float32[3] = 1;
        VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rbi.renderPass = rpSwap; rbi.framebuffer = swapFBs[imageIndex];
        rbi.renderArea = {{0, 0}, extent};
        rbi.clearValueCount = 1; rbi.pClearValues = &clear;
        vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
        setViewport(0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height));
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[postPipe]);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeLayouts[postPipe], 0, 1, &postSet, 0, nullptr);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRenderPass(cmd);
    }

    void recordFrame(uint32_t imageIndex) {
        FramePlan plan;
        buildFramePlan(plan);
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(cmd, &bi);
        recordMenuTextureUpload();
        recordSimUploads();
        recordScenePass(plan);
        if (plan.cube) {
            recordPostPass(imageIndex, postSetCube, PIPE_POST_CUBE);
        } else {
            recordBloom(plan);
            recordPostPass(imageIndex, postSetFlat, PIPE_POST_FLAT);
        }
        vkEndCommandBuffer(cmd);
    }

    // =======================================================================
    // Render loop
    // =======================================================================
    void updateStats(float dt) {
        frameMsSm += (dt * 1000.0f - frameMsSm) * 0.08f;
        float instFps = dt > 1e-5f ? 1.0f / dt : 60.0f;
        instFps = std::min(instFps, 240.0f);
        fpsSm += (instFps - fpsSm) * 0.08f;
        perfClock += dt;
        if (perfClock - lastPerfLog > 1.5) {
            lastPerfLog = perfClock;
            LOGI("perf effect=%d fps=%.1f frame=%.1fms res=%dx%d mode=%d", st.effect, fpsSm, frameMsSm, sceneTotalW, sceneH, st.outputMode);
        }
        Vec3 f = st.baseCam.fwd;
        // Aligned world: +Y is the startup screen-up direction, -Z the stage centre.
        float yaw = std::atan2(f.x, -f.z) * 180.0f / kPi;
        float pitch = std::asin(clampf(f.y, -1.0f, 1.0f)) * 180.0f / kPi;
        std::lock_guard<std::mutex> lk(statsMutex);
        statsOut[0] = fpsSm; statsOut[1] = frameMsSm;
        statsOut[2] = st.energies[0]; statsOut[3] = st.energies[1]; statsOut[4] = st.energies[2]; statsOut[5] = st.energies[3];
        statsOut[6] = st.beatPhase; statsOut[7] = st.beatPulse;
        statsOut[8] = yaw; statsOut[9] = pitch;
        statsOut[10] = st.gyroMagSm; statsOut[11] = st.linAccSm;
        statsOut[12] = static_cast<float>(st.paletteTarget);
        statsOut[13] = static_cast<float>(rd.steps());
        statsOut[14] = static_cast<float>(Physarum::kAgents);
        statsOut[15] = static_cast<float>(st.haveSensor && st.sensorsOn ? (st.gyroMagSm > 0.01f || st.linAccSm > 0.1f ? 1.0f : 0.5f) : 0.0f);
        statsOut[16] = st.audioLevel;
        statsOut[17] = st.audioBass;
        statsOut[18] = st.audioMid;
        statsOut[19] = st.audioTreble;
        statsOut[20] = st.audioBeat;
        statsOut[21] = st.audioOn ? 1.0f : 0.0f;
    }

    void renderLoop() {
        lastTime = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        bool needRecreateNext = false;
        while (running.load()) {
            if (paused.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(24));
                lastTime = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
                continue;
            }
            // Resize / mode-driven target recreation.
            uint32_t wantW = pendingW.load(), wantH = pendingH.load();
            bool stereoWanted = (pendingOutputMode.load() == kOutputVR);
            bool sizeChanged = (wantW != swapWantedW || wantH != swapWantedH || swapchain == VK_NULL_HANDLE);
            if (needRecreateNext || sizeChanged || !targetsValid || stereoWanted != sceneTargetsStereo || forceRecreateScene) {
                bool reScale = forceRecreateScene;
                forceRecreateScene = false;
                needRecreateNext = false;
                vkDeviceWaitIdle(device);
                if (sizeChanged) {
                    destroySceneTargets(); destroySwapchain();
                    if (!createSwapchain() || !createSceneTargets(stereoWanted)) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue; }
                } else if (reScale || stereoWanted != sceneTargetsStereo || !targetsValid) {
                    if (!createSceneTargets(stereoWanted)) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue; }
                }
                createPassTexSets();
            }
            auto nowTp = std::chrono::steady_clock::now();
            double now = std::chrono::duration<double>(nowTp.time_since_epoch()).count();
            float rawDt = static_cast<float>(std::max(0.0005, now - lastTime));
            float dt = static_cast<float>(std::clamp(now - lastTime, 0.0005, 0.05));
            lastTime = now;

            updateFrame(dt);

            uint32_t imageIndex = 0;
            vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);
            VkResult acq = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, semAvail, VK_NULL_HANDLE, &imageIndex);
            if (acq == VK_ERROR_OUT_OF_DATE_KHR) { needRecreateNext = true; continue; }
            if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) { std::this_thread::sleep_for(std::chrono::milliseconds(8)); continue; }
            vkResetFences(device, 1, &fence);
            vkResetCommandBuffer(cmd, 0);
            recordFrame(imageIndex);

            VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
            si.waitSemaphoreCount = 1; si.pWaitSemaphores = &semAvail; si.pWaitDstStageMask = &waitStage;
            si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
            si.signalSemaphoreCount = 1; si.pSignalSemaphores = &semDone;
            if (vkQueueSubmit(queue, 1, &si, fence) != VK_SUCCESS) { LOGE("vkQueueSubmit failed"); std::this_thread::sleep_for(std::chrono::milliseconds(20)); continue; }
            VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
            pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &semDone;
            pi.swapchainCount = 1; pi.pSwapchains = &swapchain; pi.pImageIndices = &imageIndex;
            VkResult pr = vkQueuePresentKHR(queue, &pi);
            if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
                needRecreateNext = true;
            } else if (pr != VK_SUCCESS && pr != VK_SUBOPTIMAL_KHR) {
                LOGW("vkQueuePresentKHR returned %d", pr);
            }
            updateStats(rawDt);
        }
    }

    // =======================================================================
    // Setup orchestration / teardown
    // =======================================================================
    void setDefaultParams() {
        params[P_TIME_DILATION] = 1.0f;
        params[P_MOTION_GAIN] = 1.0f;
        params[P_BLOOM] = 0.72f;
        params[P_BLOOM_THRESHOLD] = 1.0f;
        params[P_EXPOSURE] = 0.0f;
        params[P_MIRROR_ON] = 0.0f;
        params[P_DEPTH_ON] = 0.0f;
        params[P_LUT_ON] = 0.0f;
        params[P_FADER] = 0.0f;
        params[P_AUTO_PALETTE] = 1.0f;
        params[P_SENSORS_ON] = 1.0f;
        params[P_LENS_K] = 0.17f;
        params[P_LUT_SELECT] = 0.0f;
        params[P_MIRROR_X] = 2.0f;
        params[P_MIRROR_Y] = 2.0f;
        params[P_FADER_WHITE] = 0.0f;
    }

    bool initEverything(ANativeWindow* win, AAssetManager* mgr, int width, int height) {
        window = win; assets = mgr;
        setDefaultParams();
        auto t0 = std::chrono::steady_clock::now();
        if (!createVulkan(width, height)) return false;
        if (!createDescriptors()) return false;
        if (!createPipelines()) return false;
        auto t1 = std::chrono::steady_clock::now();
        LOGI("time to pipelines: %.0f ms", std::chrono::duration<double, std::milli>(t1 - t0).count());

        // Initialise procedural simulations before uploading their initial textures.
        int seedBase = 1337;
        rd.init(seedBase);
        phy.init(seedBase + 7);
        tree.build(seedBase + 21);
        rosette.build(seedBase + 33);
        auto t2 = std::chrono::steady_clock::now();
        LOGI("Sims ready: RD steps=%d, tree nodes=%zu segments=%zu blossoms=%zu, splats=%zu (%.0f ms)",
             rd.steps(), tree.nodes.size(), tree.segments.size(), tree.blossoms.size(), rosette.splats.size(),
             std::chrono::duration<double, std::milli>(t2 - t1).count());

        if (!createStaticTextures()) return false;
        if (!createStaticBuffers()) return false;
        if (!createCubeTargets()) return false;

        // Initial palette state.
        for (int i = 0; i < 5; ++i) {
            for (int c = 0; c < 4; ++c) {
                st.palette[i][c] = kPalettes[0][i][c];
                st.palFrom[i][c] = kPalettes[0][i][c];
                st.palTo[i][c] = kPalettes[0][i][c];
            }
        }
        st.paletteTarget = 0; st.paletteIndex = 0; st.paletteBlend = 1.0f;
        st.baseCam = CameraBasis{};
        st.smoothBasis = CameraBasis{};

        if (!createSwapchain()) return false;
        if (!createSceneTargets(false)) return false;
        createPassTexSets();
        auto t3 = std::chrono::steady_clock::now();
        LOGI("Init complete in %.0f ms", std::chrono::duration<double, std::milli>(t3 - t0).count());
        targetsValid = true;
        return true;
    }

    void cleanup() {
        if (device) vkDeviceWaitIdle(device);
        // swapchain & targets
        destroySceneTargets();
        freeTexSet(texSceneSet);
        for (int i = 0; i < 5; ++i) freeTexSet(texBloomSets[i]);
        if (device) { destroySwapchain(); }
        // images
        if (device) {
            for (int i = 0; i < 6; ++i) {
                if (cubeFBs[i]) { vkDestroyFramebuffer(device, cubeFBs[i], nullptr); cubeFBs[i] = VK_NULL_HANDLE; }
                if (cubeLayerViews[i]) { vkDestroyImageView(device, cubeLayerViews[i], nullptr); cubeLayerViews[i] = VK_NULL_HANDLE; }
            }
            destroyImg(cubeColor); destroyImg(cubeDepth);
            destroyImg(zomeImg); destroyImg(rdImg); destroyImg(trailImg); destroyImg(dummyImg);
            destroyImg(menuImg);
            for (auto& p : patternImg) destroyImg(p);
        }
        // buffers
        auto db = [&](VkBuffer& b, VkDeviceMemory& m, void* mapped) {
            if (b) { vkDestroyBuffer(device, b, nullptr); b = VK_NULL_HANDLE; }
            if (m) { if (mapped) vkUnmapMemory(device, m); vkFreeMemory(device, m, nullptr); m = VK_NULL_HANDLE; }
        };
        if (device) {
            db(vertexBuf, vertexMem, nullptr); db(indexBuf, indexMem, nullptr);
            db(instanceBuf, instanceMem, instanceMapped); instanceMapped = nullptr;
            db(ribbonBuf, ribbonMem, ribbonMapped); ribbonMapped = nullptr;
            db(lineBuf, lineMem, lineMapped); lineMapped = nullptr;
            db(splatBuf, splatMem, splatMapped); splatMapped = nullptr;
            db(simStaging[0], simStagingMem[0], simStagingMapped[0]); simStagingMapped[0] = nullptr;
            db(simStaging[1], simStagingMem[1], simStagingMapped[1]); simStagingMapped[1] = nullptr;
            db(menuStaging, menuStagingMem, menuStagingMapped); menuStagingMapped = nullptr;
            db(uboBuffer, uboMemory, uboMapped); uboMapped = nullptr;
        }
        if (device) {
            for (int i = 0; i < PIPE_COUNT; ++i) {
                if (pipelines[i]) { vkDestroyPipeline(device, pipelines[i], nullptr); pipelines[i] = VK_NULL_HANDLE; }
                if (pipeLayouts[i]) { vkDestroyPipelineLayout(device, pipeLayouts[i], nullptr); pipeLayouts[i] = VK_NULL_HANDLE; }
            }
            if (descPool) { vkDestroyDescriptorPool(device, descPool, nullptr); descPool = VK_NULL_HANDLE; }
            if (uboSetLayout) { vkDestroyDescriptorSetLayout(device, uboSetLayout, nullptr); uboSetLayout = VK_NULL_HANDLE; }
            if (texSetLayout) { vkDestroyDescriptorSetLayout(device, texSetLayout, nullptr); texSetLayout = VK_NULL_HANDLE; }
            if (postSetLayout) { vkDestroyDescriptorSetLayout(device, postSetLayout, nullptr); postSetLayout = VK_NULL_HANDLE; }
            if (sampRepeat) { vkDestroySampler(device, sampRepeat, nullptr); sampRepeat = VK_NULL_HANDLE; }
            if (sampClamp) { vkDestroySampler(device, sampClamp, nullptr); sampClamp = VK_NULL_HANDLE; }
            if (sampNearest) { vkDestroySampler(device, sampNearest, nullptr); sampNearest = VK_NULL_HANDLE; }
            if (fence) { vkDestroyFence(device, fence, nullptr); fence = VK_NULL_HANDLE; }
            if (semAvail) { vkDestroySemaphore(device, semAvail, nullptr); semAvail = VK_NULL_HANDLE; }
            if (semDone) { vkDestroySemaphore(device, semDone, nullptr); semDone = VK_NULL_HANDLE; }
            if (cmdPool) { vkDestroyCommandPool(device, cmdPool, nullptr); cmdPool = VK_NULL_HANDLE; }
            if (rpScene) { vkDestroyRenderPass(device, rpScene, nullptr); rpScene = VK_NULL_HANDLE; }
            if (rpSingle) { vkDestroyRenderPass(device, rpSingle, nullptr); rpSingle = VK_NULL_HANDLE; }
            if (rpSwap) { vkDestroyRenderPass(device, rpSwap, nullptr); rpSwap = VK_NULL_HANDLE; }
            vkDestroyDevice(device, nullptr); device = VK_NULL_HANDLE;
        }
        if (surface && instance) { vkDestroySurfaceKHR(instance, surface, nullptr); surface = VK_NULL_HANDLE; }
        if (instance) { vkDestroyInstance(instance, nullptr); instance = VK_NULL_HANDLE; }
        if (window) { ANativeWindow_release(window); window = nullptr; }
        targetsValid = false;
    }
};

// ===========================================================================
// Public wrapper
// ===========================================================================
VulkanRenderer::VulkanRenderer() = default;
VulkanRenderer::~VulkanRenderer() { shutdown(); }

bool VulkanRenderer::init(ANativeWindow* window, AAssetManager* assets, int width, int height) {
    if (impl_) { shutdown(); }
    impl_ = new Impl();
    if (!impl_->initEverything(window, assets, width, height)) {
        LOGE("Renderer init failed");
        impl_->cleanup();
        delete impl_; impl_ = nullptr;
        return false;
    }
    impl_->running = true;
    impl_->thread = std::thread([this] { impl_->renderLoop(); });
    return true;
}

void VulkanRenderer::shutdown() {
    if (!impl_) return;
    impl_->running = false;
    if (impl_->thread.joinable()) impl_->thread.join();
    impl_->cleanup();
    delete impl_; impl_ = nullptr;
}

void VulkanRenderer::resize(int width, int height) {
    if (impl_) { impl_->pendingW = width; impl_->pendingH = height; }
}

void VulkanRenderer::setPaused(bool paused) {
    if (impl_) impl_->paused = paused;
}

void VulkanRenderer::setEffect(int index) {
    if (impl_) impl_->pendingEffect = index;
}

void VulkanRenderer::setOutputMode(int mode) {
    if (impl_) impl_->pendingOutputMode = mode;
}

void VulkanRenderer::setPalette(int index) {
    if (impl_) impl_->pendingPalette = index;
}

void VulkanRenderer::setParams(const float* p, int n) {
    if (!impl_ || !p) return;
    for (int i = 0; i < n && i < P_COUNT; ++i) impl_->params[i] = p[i];
}

void VulkanRenderer::setSensors(const float* rot, const float* gyro, const float* accel, const float* linear) {
    if (!impl_) return;
    std::lock_guard<std::mutex> lk(impl_->sensorMutex);
    if (rot) std::memcpy(impl_->sensorRot, rot, sizeof(impl_->sensorRot));
    if (gyro) std::memcpy(impl_->sensorGyro, gyro, sizeof(impl_->sensorGyro));
    if (accel) std::memcpy(impl_->sensorAccel, accel, sizeof(impl_->sensorAccel));
    if (linear) std::memcpy(impl_->sensorLinear, linear, sizeof(impl_->sensorLinear));
    impl_->sensorSeq++;
}

void VulkanRenderer::setAudio(const float* audio, int n) {
    if (!impl_) return;
    std::lock_guard<std::mutex> lk(impl_->audioMutex);
    for (int i = 0; i < 5; ++i) impl_->audioIn[i] = (audio && i < n) ? audio[i] : 0.0f;
    impl_->audioStamp = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
}

void VulkanRenderer::setDisplayMetrics(float xdpi, float ydpi) {
    if (!impl_) return;
    float x = (std::isfinite(xdpi) && xdpi > 0.0f) ? xdpi : 0.0f;
    float y = (std::isfinite(ydpi) && ydpi > 0.0f) ? ydpi : 0.0f;
    float dpi = (x > 0.0f && y > 0.0f) ? 0.5f * (x + y) : std::max(x, y);
    impl_->displayDpi.store(dpi, std::memory_order_relaxed);
}

void VulkanRenderer::setPointer(float x, float y, float dx, float dy, int action) {
    if (!impl_) return;
    std::lock_guard<std::mutex> lk(impl_->inputMutex);
    if (impl_->pointerEvents.size() > 64) impl_->pointerEvents.pop_front();
    impl_->pointerEvents.push_back({x, y, dx, dy, action});
}

void VulkanRenderer::resetView() {
    if (impl_) impl_->resetViewRequested = true;
}

void VulkanRenderer::resetCamera() {
    if (impl_) impl_->resetCameraRequested = true;
}

void VulkanRenderer::setMenuState(bool visible, bool recenter) {
    if (!impl_) return;
    std::lock_guard<std::mutex> lk(impl_->menuStateMutex);
    if (visible) {
        impl_->menuReqVisible = true;
        if (recenter) impl_->menuReqRecenter = true;
    } else {
        impl_->menuReqVisible = false;
        impl_->menuReqRecenter = false;
    }
}

void VulkanRenderer::setMenuTexture(int width, int height, const uint8_t* rgba, int stride) {
    if (!impl_ || !rgba || width != kMenuW || height != kMenuH || stride < width * 4) return;
    const size_t rowBytes = static_cast<size_t>(kMenuW) * 4;
    std::lock_guard<std::mutex> lk(impl_->menuTexMutex);
    impl_->pendingMenuTex.resize(rowBytes * kMenuH);
    if (stride == static_cast<int>(rowBytes)) {
        std::memcpy(impl_->pendingMenuTex.data(), rgba, rowBytes * kMenuH);
    } else {
        for (int y = 0; y < kMenuH; ++y) {
            std::memcpy(impl_->pendingMenuTex.data() + rowBytes * y, rgba + static_cast<size_t>(stride) * y, rowBytes);
        }
    }
    impl_->pendingMenuTexFlag = true;
}

void VulkanRenderer::getMenuHit(float* out) {
    if (!out) return;
    if (!impl_) { std::memset(out, 0, sizeof(float) * 4); return; }
    std::lock_guard<std::mutex> lk(impl_->menuStateMutex);
    std::memcpy(out, impl_->menuHitOut, sizeof(float) * 4);
}

bool VulkanRenderer::pickMenu(float sx, float sy, float* out) {
    if (!impl_ || !out) return false;
    return impl_->pickMenuState(sx, sy, out);
}

void VulkanRenderer::getStats(float* out) {
    if (!out) return;
    if (!impl_) { std::memset(out, 0, sizeof(float) * 24); return; }
    std::lock_guard<std::mutex> lk(impl_->statsMutex);
    std::memcpy(out, impl_->statsOut, sizeof(float) * 24);
}

std::string VulkanRenderer::rendererInfo() {
    return impl_ ? impl_->info : std::string("No renderer");
}

} // namespace amazing
