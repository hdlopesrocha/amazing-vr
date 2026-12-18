#pragma once
#include <cstdint>
#include <vector>
#include "math3d.h"

namespace microdose {

// ---------------------------------------------------------------------------
// Gray-Scott reaction-diffusion field (G.2 Turing Bloom)
// ---------------------------------------------------------------------------
class GrayScott {
public:
    static constexpr int kW = 128;
    static constexpr int kH = 128;
    void init(uint32_t seed);
    void step(int substeps, float feed, float kill);
    void uploadPixels();
    int steps() const { return steps_; }
    const uint8_t* pixels() const { return tex_.data(); }
    static constexpr int texSize() { return kW * kH * 4; }

private:
    std::vector<float> a_, b_, a2_, b2_;
    std::vector<uint8_t> tex_;
    int steps_ = 0;
};

// ---------------------------------------------------------------------------
// Physarum polycephalum transport network (G.5 Mycelial Choir)
// ---------------------------------------------------------------------------
class Physarum {
public:
    static constexpr int kW = 288;
    static constexpr int kH = 162;
    static constexpr int kAgents = 16000;
    void init(uint32_t seed);
    void step(int substeps, float dilation);
    void uploadPixels();
    const uint8_t* pixels() const { return tex_.data(); }
    static constexpr int texSize() { return kW * kH * 4; }
    int steps() const { return steps_; }
    float voiceX(int i) const { return foodX_[i]; }
    float voiceY(int i) const { return foodY_[i]; }

private:
    struct Agent { float x, y, a; };
    float sample(float x, float y) const;
    std::vector<Agent> agents_;
    std::vector<float> trail_, trail2_;
    std::vector<uint8_t> tex_;
    float foodX_[4]{0.24f, 0.73f, 0.52f, 0.86f};
    float foodY_[4]{0.34f, 0.30f, 0.72f, 0.74f};
    float displayMax_ = 100.0f;
    int steps_ = 0;
    uint32_t rng_ = 1;
    float rand01();
};

// ---------------------------------------------------------------------------
// Space colonisation tree (G.4 Lumen Roots / G.10 Aurora Mycelium)
// ---------------------------------------------------------------------------
struct TreeSegment {
    Vec2 a, b;
    float width;   // half width in p-space units
    float birth;   // iteration at which this branch sprouted
    int depth;
};

struct TreeNode {
    Vec2 p;
    float width;
    float birth;
    int parent;
    int depth;
};

struct Blossom {
    Vec2 p;
    float size;
    float birth;
    float hue;
    float sparkle;
};

class SpaceTree {
public:
    void build(uint32_t seed);
    std::vector<TreeNode> nodes;
    std::vector<TreeSegment> segments;
    std::vector<Blossom> blossoms;
    float maxBirth = 1.0f;
};

// ---------------------------------------------------------------------------
// Gaussian splat rosette template (G.6 Prism Splat Blossom)
// ---------------------------------------------------------------------------
struct SplatTemplate {
    Vec3 pos;
    Vec3 axisU;    // long splat axis * radius
    Vec3 axisV;    // short splat axis * radius
    float opacity;
    float hue;
    float glow;
    float emissive;
};

class SplatRosette {
public:
    void build(uint32_t seed);
    std::vector<SplatTemplate> splats;
};

// ---------------------------------------------------------------------------
// CPU procedurally painted textures
// ---------------------------------------------------------------------------
void generateZomeTexture(int w, int h, std::vector<uint8_t>& rgba);
void generatePatternTexture(int index, int w, int h, std::vector<uint8_t>& rgba);

} // namespace microdose
