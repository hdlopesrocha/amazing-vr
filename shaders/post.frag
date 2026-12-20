#version 450
#ifndef POST_CUBE
#define POST_CUBE 0
#endif
#extension GL_GOOGLE_include_directive : require

layout(set = 0, binding = 0, std140) uniform PostUBO {
    mat4 viewProj;
    mat4 view;
    vec4 camRight;    // xyz = right (camera at capture time)
    vec4 camUp;       // xyz = up, w = unused
    vec4 camFwd;      // xyz = forward
    vec4 camPos;      // w = real time
    vec4 resolution;  // x = swap W, y = swap H, z = swap aspect, w = output mode
    vec4 palette[5];
    vec4 signals;     // x = bloom intensity, y = unused, z = fader white, w = grain
    vec4 signals2;
    vec4 motion;
    vec4 pointer;     // x = exposure compensation, y = mirror offset, z = unused, w = unused
    vec4 energies;
    vec4 fx;          // x = effect, y = fx time, z = beat, w = time dilation
    vec4 fx2;         // x = swap W, y = swap H, z = eyeAspect, w = lens k
    vec4 style;       // x = mirror opacity, y = depth opacity, z = LUT alpha, w = fader alpha
    vec4 misc;        // x = mirror X count, y = mirror Y count, z = LUT select, w = bloom threshold
    vec4 menuCenterW; // xyz = world-space menu panel centre, w = half width
    vec4 menuRight;   // xyz = menu right axis, w = half height
    vec4 menuUp;      // xyz = menu up axis, w = visible flag
    vec4 menuNormal;  // xyz = panel normal pointing at the viewer, w = opacity
    vec4 menuMisc;    // x = projection aspect, y = tan(fovY/2), z = unused, w = VR eye optical-centre shift
    vec4 audio;       // x = bass, y = mid, z = high, w = level
    vec4 audio2;      // x = audio beat envelope, y = active, z,w = unused
} p;

layout(set = 0, binding = 1) uniform sampler2D uScene;
layout(set = 0, binding = 2) uniform sampler2D uBloomHalf;
layout(set = 0, binding = 3) uniform sampler2D uBloomWide;
layout(set = 0, binding = 4) uniform sampler2D uDepth;
layout(set = 0, binding = 5) uniform sampler2DArray uCube;
layout(set = 0, binding = 6) uniform sampler2D uMenu;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

const float PI = 3.141592653589793;

vec3 pal(float x) {
    x = clamp(x, 0.0, 1.0) * 4.0;
    int i = int(floor(x));
    float f = x - float(i);
    f = f * f * (3.0 - 2.0 * f);
    return mix(p.palette[i].rgb, p.palette[min(i + 1, 4)].rgb, f);
}

float hash21(vec2 p2) {
    vec3 p3 = fract(vec3(p2.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

// Mirrored tiling / kaleidoscopic fold: counts mirrors across the output.
vec2 foldUV(vec2 uv, vec2 counts, vec2 off) {
    vec2 x = uv * counts + off + 1.0;
    return abs(fract(x * 0.5) * 2.0 - 1.0);
}

// ---------------------------------------------------------------------------
// Cubemap-array lookup (faces rendered with our own bases, no hardware cube rules)
// ---------------------------------------------------------------------------
#if POST_CUBE
vec3 cubeSample(vec3 d) {
    // Face bases (F, U) must match the capture cameras in vulkan_renderer.cpp:
    //   0:+X/+Y  1:-X/+Y  2:+Y/+Z  3:-Y/-Z  4:+Z/+Y  5:-Z/+Y
    const vec3 Fs[6] = vec3[6](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0),
                               vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1));
    const vec3 Us[6] = vec3[6](vec3(0, 1, 0), vec3(0, 1, 0), vec3(0, 0, 1),
                               vec3(0, 0, -1), vec3(0, 1, 0), vec3(0, 1, 0));
    const vec3 Rs[6] = vec3[6](vec3(0, 0, 1), vec3(0, 0, -1), vec3(1, 0, 0),
                               vec3(1, 0, 0), vec3(-1, 0, 0), vec3(1, 0, 0));
    vec3 ad = abs(d);
    int face;
    if (ad.x >= ad.y && ad.x >= ad.z) face = d.x > 0.0 ? 0 : 1;
    else if (ad.y >= ad.z) face = d.y > 0.0 ? 2 : 3;
    else face = d.z > 0.0 ? 4 : 5;
    float f = dot(d, Fs[face]);
    vec3 q = d / max(f, 1e-5);
    vec2 uv = vec2(0.5 + 0.5 * dot(q, Rs[face]), 0.5 - 0.5 * dot(q, Us[face]));
    uv = clamp(uv, 0.001, 0.999);
    return texture(uCube, vec3(uv, float(face))).rgb;
}

vec3 cubeWithGlow(vec3 d) {
    vec3 c = cubeSample(d);
    float th = p.misc.w * 0.85;
    // Tangent frame around the view direction for a cheap in-cube bloom halo.
    vec3 ref = abs(d.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 t1 = normalize(cross(d, ref));
    vec3 t2 = cross(d, t1);
    vec3 halo = vec3(0.0);
    const vec2 taps[6] = vec2[6](vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1), vec2(0.7, 0.7), vec2(-0.7, -0.7));
    for (int i = 0; i < 6; i++) {
        float rad = (i < 4) ? 0.035 : 0.075;
        vec3 dir = normalize(d + (t1 * taps[i].x + t2 * taps[i].y) * rad);
        vec3 s = cubeSample(dir);
        float br = max(s.r, max(s.g, s.b));
        halo += max(s - vec3(th), 0.0) * smoothstep(th * 0.5, th * 1.5, br);
    }
    return c + halo * (p.signals.x * 0.42);
}

vec2 equirectDirUV(vec2 e) {
    // Matches dirToEquirect / equirectToDir in common.glsl.
    float theta = (e.x - 0.5) * 2.0 * PI;
    float phi = (0.5 - e.y) * PI;
    return vec2(theta, phi);
}

vec3 equirectDir(vec2 e) {
    float theta = (e.x - 0.5) * 2.0 * PI;
    float phi = (0.5 - e.y) * PI;
    return vec3(cos(phi) * sin(theta), sin(phi), -cos(phi) * cos(theta));
}

vec3 domeDir(vec2 c) {
    // c in [-1,1]^2, equidistant azimuthal projection: r=0 zenith, r=1 horizon.
    float r = length(c);
    float theta = min(r, 1.0) * (PI * 0.5);
    vec2 az = r > 1e-5 ? c / r : vec2(0.0);
    vec3 radial = p.camRight.xyz * az.x - p.camUp.xyz * az.y;
    return normalize(p.camFwd.xyz * cos(theta) + radial * sin(theta));
}

// ---------------------------------------------------------------------------
// Flat / VR scene sampling
// ---------------------------------------------------------------------------
#endif // POST_CUBE

vec3 sampleFlatScene(vec2 sceneUV) {
    vec3 c = texture(uScene, sceneUV).rgb;
    return c;
}

vec3 sampleBloom(vec2 sceneUV) {
    return texture(uBloomHalf, sceneUV).rgb * 0.66 + texture(uBloomWide, sceneUV).rgb * 0.95;
}

vec2 vrWarp(vec2 local, float aspect, float k) {
    vec2 c = (local - 0.5) * vec2(2.0 * aspect, 2.0);
    float r2 = dot(c, c);
    float f = 1.0 + k * r2 + 0.30 * k * k * r2 * r2;
    c *= f;
    return c / vec2(2.0 * aspect, 2.0) + 0.5;
}

float insideUnit(vec2 v) {
    vec2 s = step(vec2(0.0), v) * step(v, vec2(1.0));
    return s.x * s.y;
}

// Returns RGB lens-distorted scene colour for one eye; local is eye-local 0..1.
vec3 vrScene(vec2 local, float eye, float aspect, float k, out vec2 greenUV) {
    vec2 rUV = vrWarp(local, aspect, k * 0.93);
    vec2 gUV = vrWarp(local, aspect, k);
    vec2 bUV = vrWarp(local, aspect, k * 1.075);
    vec3 col;
    col.r = texture(uScene, vec2((eye + rUV.x) * 0.5, rUV.y)).r * insideUnit(rUV);
    col.g = texture(uScene, vec2((eye + gUV.x) * 0.5, gUV.y)).g * insideUnit(gUV);
    col.b = texture(uScene, vec2((eye + bUV.x) * 0.5, bUV.y)).b * insideUnit(bUV);
    greenUV = vec2((eye + gUV.x) * 0.5, gUV.y);
    // Fade near the lens boundary to black.
    vec2 c = (local - 0.5) * 2.0;
    float edge = 1.0 - smoothstep(0.78, 1.02, length(c * vec2(min(aspect, 1.3), 1.0)));
    return col * edge;
}

// ---------------------------------------------------------------------------
// Depth grading, LUT, exposure, tone-mapping, fader
// ---------------------------------------------------------------------------
vec3 applyDepthGrade(vec3 col, vec2 depthUV) {
    float dz = texture(uDepth, depthUV).r;
    const float zN = 0.06, zF = 80.0;
    float lin = (zN * zF) / (zF - dz * (zF - zN));
    float zn = clamp((lin - 0.05) / (13.0 - 0.05), 0.0, 1.0);
    // Quantise to five distance steps (Depth module "Steps").
    float q = floor(zn * 5.0 + 0.5) / 5.0;
    vec3 tint = pal(q);
    float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
    vec3 graded = col * (0.50 + 0.68 * tint) + tint * (0.045 + 0.12 * l) * (0.4 + q);
    // Emissive accents on near and far strata.
    graded += pal(0.95 - 0.1 * q) * 0.06 * (0.5 + 0.5 * sin(zn * 22.0));
    return mix(col, graded, clamp(p.style.y, 0.0, 1.0) * 0.74);
}

vec3 applyLut(vec3 col) {
    float a = clamp(p.style.z, 0.0, 1.0);
    if (a < 0.001) return col;
    int sel = int(p.misc.z + 0.5);
    vec3 c = col;
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    // Saturation + split-toning + channel gamma twists (3 looks).
    float sat = 1.10 + 0.07 * float(sel);
    c = mix(vec3(l), c, sat);
    if (sel == 0) {
        c += (1.0 - smoothstep(0.0, 0.45, l)) * vec3(-0.015, 0.020, 0.050);
        c += smoothstep(0.45, 1.0, l) * vec3(0.05, 0.012, -0.040);
    } else if (sel == 1) {
        c += (1.0 - smoothstep(0.0, 0.45, l)) * vec3(0.035, -0.010, 0.045);
        c += smoothstep(0.45, 1.0, l) * vec3(0.055, 0.030, -0.035);
        c.g *= 1.03;
    } else {
        c += (1.0 - smoothstep(0.0, 0.45, l)) * vec3(-0.020, 0.035, 0.025);
        c += smoothstep(0.45, 1.0, l) * vec3(0.045, 0.035, -0.025);
        c.b *= 0.95;
    }
    c = max(c, 0.0);
    return mix(col, c, a);
}

vec3 finish(vec3 col, vec2 vigUV, vec2 grainUV) {
    col = applyLut(col);
    col *= exp2(p.pointer.x);
    // ACES filmic tone mapping.
    col = max(col, 0.0);
    vec3 x = col * 0.72;
    vec3 mapped = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
    col = clamp(mapped, 0.0, 1.0);
    col = sqrt(col); // fast gamma 2.0 approximation (cheaper on software Vulkan)
    // Vignette and film grain.
    float vr = length(vigUV * 2.0 - 1.0);
    col *= 1.0 - 0.30 * pow(clamp(vr * 0.82, 0.0, 1.0), 2.3) * p.signals.w;
    col += (hash21(grainUV * vec2(1931.0, 1097.0) + floor(p.camPos.w * 24.0) * 7.13) - 0.5) * 0.020 * p.signals.w;
    // Fader overlay (black or white).
    col = mix(col, vec3(p.signals.z > 0.5 ? 1.0 : 0.0), clamp(p.style.w, 0.0, 1.0));
    return clamp(col, 0.0, 1.0);
}

// World-space interactive menu panel. The UI is a textured 3D quad anchored in front of the
// viewer (fixed in the scene, not head-locked), sampled by the same per-eye ray that drew the
// frame so it receives correct stereo parallax and lens pre-distortion.
vec3 overlayMenu(vec3 col, vec2 sceneUV, bool vr, float eye) {
    if (p.menuUp.w < 0.5) return col;
    // VR passes the atlas eye UV from vrScene(); convert to eye-local 0..1 UV.
    if (vr) sceneUV.x = sceneUV.x * 2.0 - eye;
    vec3 ro = vec3(0.0);
    if (vr) ro = p.camRight.xyz * ((eye < 0.5 ? -0.5 : 0.5) * 0.064);
    float aspect = p.menuMisc.x;
    float tanHalf = p.menuMisc.y;
    vec2 ndc = vec2(sceneUV.x * 2.0 - 1.0, 1.0 - sceneUV.y * 2.0);
    vec3 rd = normalize(p.camFwd.xyz + p.camRight.xyz * (ndc.x * aspect * tanHalf)
                        + p.camUp.xyz * (ndc.y * tanHalf));
    float denom = dot(rd, p.menuNormal.xyz);
    if (denom > -1e-4) return col;
    float t = dot(p.menuCenterW.xyz - ro, p.menuNormal.xyz) / denom;
    if (t <= 0.0) return col;
    vec3 pt = ro + rd * t;
    vec3 local = pt - p.menuCenterW.xyz;
    float u = dot(local, p.menuRight.xyz) / max(1e-4, p.menuCenterW.w);
    float v = dot(local, p.menuUp.xyz) / max(1e-4, p.menuRight.w);
    if (u < -1.0 || u > 1.0 || v < -1.0 || v > 1.0) return col;
    vec2 uv = vec2(u * 0.5 + 0.5, 0.5 - v * 0.5);
    vec4 m = texture(uMenu, uv);
    // Bitmap pixels are premultiplied RGBA.
    float opacity = clamp(p.menuNormal.w, 0.0, 1.0);
    float a = clamp(m.a * opacity, 0.0, 1.0);
    return col * (1.0 - a) + m.rgb * opacity;
}

void main() {
    float mode = p.resolution.w;
    float mirrorOpacity = clamp(p.style.x, 0.0, 1.0);
    bool useMirror = mirrorOpacity > 0.001;
    vec2 mCounts = vec2(max(1.0, p.misc.x), max(1.0, p.misc.y));
    vec2 mOff = vec2(p.pointer.y + 0.11 * sin(p.fx.y * 0.17), 0.07 * cos(p.fx.y * 0.13));
    float bloomInt = p.signals.x;
    float th = p.misc.w;
#if POST_CUBE
        // ====================== 360 EQUIRECT / FULLDOME ====================
        float aspect = p.resolution.z;
        vec3 col = vec3(0.0);
        vec2 vigUV = vUv;
        bool valid = true;
        vec2 mirrorLocal = vec2(0.0);
        if (mode < 2.5) {
            // 2:1 equirectangular frame letterboxed into the window.
            float regW, regH;
            if (aspect > 2.0) { regH = 1.0; regW = 2.0 / aspect; }
            else { regW = 1.0; regH = aspect / 2.0; }
            vec2 off = vec2((1.0 - regW) * 0.5, (1.0 - regH) * 0.5);
            vec2 e = vec2((vUv.x - off.x) / regW, (vUv.y - off.y) / regH);
            valid = e.x >= 0.0 && e.x <= 1.0 && e.y >= 0.0 && e.y <= 1.0;
            vigUV = e;
            vec3 dir = equirectDir(clamp(e, 0.0, 1.0));
            col = cubeWithGlow(dir);
            if (useMirror) {
                vec2 em = foldUV(clamp(e, 0.0, 1.0), mCounts, mOff);
                col = mix(col, cubeWithGlow(equirectDir(em)), mirrorOpacity);
            }
        } else {
            // Equidistant fulldome master: circular 180° dome within the square window.
            vec2 c = vec2((vUv.x - 0.5) * aspect, (vUv.y - 0.5)) / 0.5;
            float r = length(c);
            valid = r <= 1.0;
            vigUV = c * 0.5 + 0.5;
            col = cubeWithGlow(domeDir(c));
            if (useMirror) {
                vec2 e = foldUV(clamp(c * 0.5 + 0.5, 0.0, 1.0), mCounts, mOff);
                vec2 cm = e * 2.0 - 1.0;
                if (length(cm) > 1.0) cm = cm / length(cm);
                col = mix(col, cubeWithGlow(domeDir(cm)), mirrorOpacity);
            }
            // Dome horizon rim glow.
            col += pal(0.8) * 0.18 * smoothstep(0.96, 1.0, r) * step(r, 1.001);
        }
        if (!valid) {
            outColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
        col = finish(col, vigUV, vUv);
        outColor = vec4(col, 1.0);
#else
    if (mode < 0.5) {
        // ============================ FLAT / VJ ============================
        vec2 sceneUV = vUv;
        vec3 col = sampleFlatScene(sceneUV);
        vec3 bloom = sampleBloom(sceneUV);
        if (useMirror) {
            vec2 m = foldUV(vUv, mCounts, mOff);
            vec3 cm = sampleFlatScene(m);
            vec3 bm = sampleBloom(m);
            col = mix(col, cm, mirrorOpacity);
            bloom = mix(bloom, bm, mirrorOpacity);
        }
        // Depth grade uses the primary image's depth buffer.
        if (p.style.y > 0.001) col = applyDepthGrade(col, sceneUV);
        col += bloom * bloomInt * 0.42;
        col = finish(col, vUv, vUv);
        col = overlayMenu(col, vUv, false, 0.0);
        outColor = vec4(col, 1.0);
    } else {
        // ============================ VR STEREO ===========================
        float eye = vUv.x < 0.5 ? 0.0 : 1.0;
        vec2 local = vec2(clamp((vUv.x - eye * 0.5) * 2.0, 0.0, 1.0), vUv.y);
        // Shift each eye's optical centre inward onto the viewer lens (IPD/2 from screen
        // centre) rather than the physical half-screen centre. Without this, wide phones
        // put the stereo images farther apart than the lenses and the eyes cannot fuse them.
        float eyeShift = p.menuMisc.w;
        float lensLocalX = local.x + (eye < 0.5 ? -eyeShift : eyeShift);
        vec2 eyeLocal = vec2(clamp(lensLocalX, 0.0, 1.0), local.y);
        float eyeAspect = p.fx2.z;
        float k = p.fx2.w;
        vec2 gUV;
        vec3 col = vrScene(eyeLocal, eye, eyeAspect, k, gUV);
        vec3 bloom = sampleBloom(gUV);
        vec2 depthUV = gUV;
        if (useMirror) {
            vec2 m = foldUV(eyeLocal, mCounts, mOff);
            vec2 gmUV;
            vec3 cm = vrScene(m, eye, eyeAspect, k, gmUV);
            vec3 bm = sampleBloom(gmUV);
            col = mix(col, cm, mirrorOpacity);
            bloom = mix(bloom, bm, mirrorOpacity);
        }
        if (p.style.y > 0.001) col = applyDepthGrade(col, depthUV);
        col += bloom * bloomInt * 0.42;
        // Per-eye lens vignette, then the world-space 3D menu panel sampled through the
        // pre-distorted eye ray (gUV) so it lines up with the stereo scene.
        vec3 finalCol = finish(col, eyeLocal, local + vec2(eye * 0.37, 0.0));
        finalCol = overlayMenu(finalCol, gUV, true, eye);
        outColor = vec4(finalCol, 1.0);
    }
#endif
}
