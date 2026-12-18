#include "effects.h"
#include <cmath>
#include <cstring>
#include <algorithm>

namespace microdose {

// ===========================================================================
// Gray-Scott reaction-diffusion
// ===========================================================================
void GrayScott::init(uint32_t seed) {
    a_.assign(kW * kH, 1.0f);
    b_.assign(kW * kH, 0.0f);
    a2_.resize(kW * kH);
    b2_.resize(kW * kH);
    tex_.resize(kW * kH * 4);
    auto seedAt = [&](float nxp, float nyp, float rad) {
        int cx = static_cast<int>(nxp * kW);
        int cy = static_cast<int>(nyp * kH);
        int r = static_cast<int>(rad);
        for (int y = cy - r; y <= cy + r; ++y) {
            for (int x = cx - r; x <= cx + r; ++x) {
                int xx = (x + kW) % kW, yy = (y + kH) % kH;
                float dx = x - nxp * kW, dy = y - nyp * kH;
                if (dx * dx + dy * dy <= rad * rad) {
                    int i = yy * kW + xx;
                    b_[i] = 1.0f;
                    a_[i] = 0.35f;
                }
            }
        }
    };
    // 12 activator seeds: one at centre and eleven on a ring (report section G.2).
    seedAt(0.5f, 0.5f, 2.0f);
    for (int k = 0; k < 11; ++k) {
        float ang = kTau * k / 11.0f + 0.17f * hash11(seed + k);
        seedAt(0.5f + 0.30f * std::cos(ang), 0.5f + 0.30f * std::sin(ang), 1.7f + hash11(k + seed) * 0.8f);
    }
    steps_ = 0;
    // Grow an established, visually rich field before the first frame.
    step(1600, 0.0545f, 0.062f);
}

void GrayScott::step(int substeps, float feed, float kill) {
    feed = clampf(feed, 0.030f, 0.070f);
    kill = clampf(kill, 0.055f, 0.065f);
    constexpr float dA = 1.0f, dB = 0.5f;
    for (int s = 0; s < substeps; ++s) {
        for (int y = 0; y < kH; ++y) {
            int yu = ((y - 1 + kH) % kH) * kW;
            int yc = y * kW;
            int yd = ((y + 1) % kH) * kW;
            for (int x = 0; x < kW; ++x) {
                int xl = (x - 1 + kW) % kW;
                int xr = (x + 1) % kW;
                float a = a_[yc + x], b = b_[yc + x];
                float la = 0.2f * (a_[yc + xl] + a_[yc + xr] + a_[yu + x] + a_[yd + x])
                         + 0.05f * (a_[yu + xl] + a_[yu + xr] + a_[yd + xl] + a_[yd + xr]) - a;
                float lb = 0.2f * (b_[yc + xl] + b_[yc + xr] + b_[yu + x] + b_[yd + x])
                         + 0.05f * (b_[yu + xl] + b_[yu + xr] + b_[yd + xl] + b_[yd + xr]) - b;
                float abb = a * b * b;
                a2_[yc + x] = clampf(a + dA * la - abb + feed * (1.0f - a), 0.0f, 1.0f);
                b2_[yc + x] = clampf(b + dB * lb + abb - (kill + feed) * b, 0.0f, 1.0f);
            }
        }
        a_.swap(a2_);
        b_.swap(b2_);
        ++steps_;
    }
    uploadPixels();
}

void GrayScott::uploadPixels() {
    for (int i = 0; i < kW * kH; ++i) {
        float av = clampf(a_[i], 0.0f, 1.0f);
        float bv = clampf(b_[i], 0.0f, 1.0f);
        tex_[i * 4 + 0] = static_cast<uint8_t>(av * 255.0f);
        // Rescale inhibitor B (typical range 0..0.43) into a full 0..1 data channel.
        tex_[i * 4 + 1] = static_cast<uint8_t>(clampf(bv * 2.55f, 0.0f, 1.0f) * 255.0f);
        tex_[i * 4 + 2] = static_cast<uint8_t>(clampf(bv * 4.8f, 0.0f, 1.0f) * 255.0f);
        tex_[i * 4 + 3] = 255;
    }
}

// ===========================================================================
// Physarum
// ===========================================================================
float Physarum::rand01() {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFFF) / 16777216.0f;
}

float Physarum::sample(float x, float y) const {
    x = std::fmod(x + kW * 16.0f, static_cast<float>(kW));
    y = std::fmod(y + kH * 16.0f, static_cast<float>(kH));
    int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    int x1 = (x0 + 1) % kW, y1 = (y0 + 1) % kH;
    x0 %= kW; y0 %= kH;
    float fx = x - std::floor(x), fy = y - std::floor(y);
    float a = trail_[y0 * kW + x0], b = trail_[y0 * kW + x1];
    float c = trail_[y1 * kW + x0], d = trail_[y1 * kW + x1];
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
}

void Physarum::init(uint32_t seed) {
    rng_ = seed ? seed : 0x9E3779B9u;
    agents_.resize(kAgents);
    for (auto& ag : agents_) {
        ag.x = rand01() * kW;
        ag.y = rand01() * kH;
        ag.a = rand01() * kTau;
    }
    trail_.assign(kW * kH, 0.0f);
    trail2_.assign(kW * kH, 0.0f);
    tex_.resize(kW * kH * 4);
    displayMax_ = 80.0f;
    steps_ = 0;
    step(240, 1.0f);
}

void Physarum::step(int substeps, float dilation) {
    int n = std::max(0, std::min(6, static_cast<int>(std::round(substeps * dilation))));
    if (n == 0) return;
    const float dSense = 7.5f;
    const float turnAngle = 0.55f;
    for (int s = 0; s < n; ++s) {
        // 1. Sense, turn, move and deposit.
        for (auto& ag : agents_) {
            float hx = std::cos(ag.a) * dSense, hy = std::sin(ag.a) * dSense;
            float F = sample(ag.x + hx, ag.y + hy);
            float FL = sample(ag.x + hx * std::cos(turnAngle) - hy * std::sin(turnAngle),
                              ag.y + hx * std::sin(turnAngle) + hy * std::cos(turnAngle));
            float FR = sample(ag.x + hx * std::cos(-turnAngle) - hy * std::sin(-turnAngle),
                              ag.y + hx * std::sin(-turnAngle) + hy * std::cos(-turnAngle));
            if (F >= FL && F >= FR) {
                // keep heading
            } else if (FL > FR) {
                ag.a += 0.42f;
            } else if (FR > FL) {
                ag.a -= 0.42f;
            } else {
                ag.a += (rand01() - 0.5f) * 0.6f;
            }
            ag.x += std::cos(ag.a);
            ag.y += std::sin(ag.a);
            if (ag.x < 0) ag.x += kW; else if (ag.x >= kW) ag.x -= kW;
            if (ag.y < 0) ag.y += kH; else if (ag.y >= kH) ag.y -= kH;
            int ix = std::min(kW - 1, std::max(0, static_cast<int>(ag.x)));
            int iy = std::min(kH - 1, std::max(0, static_cast<int>(ag.y)));
            trail_[iy * kW + ix] += 4.2f;
        }
        // 2. Diffuse (60% nine-point, 40% old), decay and leak from the four voices.
        for (int y = 0; y < kH; ++y) {
            int yu = (y - 1 + kH) % kH, yc = y, yd = (y + 1) % kH;
            for (int x = 0; x < kW; ++x) {
                int xl = (x - 1 + kW) % kW, xr = (x + 1) % kW;
                float center = trail_[yc * kW + x];
                float diff = (4.0f * center
                            + 2.0f * (trail_[yc * kW + xl] + trail_[yc * kW + xr] + trail_[yu * kW + x] + trail_[yd * kW + x])
                            + 1.0f * (trail_[yu * kW + xl] + trail_[yu * kW + xr] + trail_[yd * kW + xl] + trail_[yd * kW + xr])) / 16.0f;
                float v = (0.60f * diff + 0.40f * center) * 0.91f;
                trail2_[yc * kW + x] = v;
            }
        }
        static const float radius[4] = {16.f, 15.f, 17.f, 12.f};
        static const float strength[4] = {0.50f, 0.50f, 0.55f, 0.35f};
        for (int f = 0; f < 4; ++f) {
            float fx = foodX_[f] * kW, fy = foodY_[f] * kH;
            float sigma2 = radius[f] * radius[f] * 0.36f;
            int x0 = std::max(0, (int)(fx - radius[f] * 1.7f)), x1 = std::min(kW - 1, (int)(fx + radius[f] * 1.7f));
            int y0 = std::max(0, (int)(fy - radius[f] * 1.7f)), y1 = std::min(kH - 1, (int)(fy + radius[f] * 1.7f));
            for (int y = y0; y <= y1; ++y) {
                for (int x = x0; x <= x1; ++x) {
                    float dx = x - fx, dy = y - fy;
                    float g = std::exp(-(dx * dx + dy * dy) / sigma2);
                    trail2_[y * kW + x] += strength[f] * g * 0.22f;
                }
            }
        }
        trail_.swap(trail2_);
        ++steps_;
    }
    uploadPixels();
}

void Physarum::uploadPixels() {
    float mx = 1.0f;
    for (float v : trail_) mx = std::max(mx, v);
    displayMax_ = displayMax_ * 0.90f + mx * 0.10f;
    float inv = 1.0f / std::max(18.0f, displayMax_ * 1.02f);
    for (int i = 0; i < kW * kH; ++i) {
        float v = clampf(trail_[i] * inv, 0.0f, 1.0f);
        tex_[i * 4 + 0] = static_cast<uint8_t>(v * 255.0f);
        tex_[i * 4 + 1] = 0;
        tex_[i * 4 + 2] = 0;
        tex_[i * 4 + 3] = 255;
    }
}

// ===========================================================================
// Space colonisation tree
// ===========================================================================
void SpaceTree::build(uint32_t seed) {
    nodes.clear();
    segments.clear();
    blossoms.clear();
    uint32_t rng = seed ? seed : 1234567u;
    auto rnd = [&]() {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng & 0xFFFFFF) / 16777216.0f;
    };
    auto gauss = [&]() {
        float u1 = std::max(1e-6f, rnd()), u2 = rnd();
        return std::sqrt(-2.0f * std::log(u1)) * std::cos(kTau * u2);
    };
    Vec2 root(0.0f, -0.405f);
    struct Attr { Vec2 p; bool active; };
    std::vector<Attr> attrs;
    const int clusters = 7;
    const float angles[clusters] = {24.f, 45.f, 67.f, 89.f, 111.f, 133.f, 155.f};
    const float radius[clusters] = {0.47f, 0.56f, 0.59f, 0.63f, 0.59f, 0.57f, 0.48f};
    for (int c = 0; c < clusters; ++c) {
        float a = angles[c] * kPi / 180.0f;
        Vec2 center = root + Vec2(std::cos(a), std::sin(a)) * radius[c];
        for (int k = 0; k < 86; ++k) {
            Vec2 p(center.x + gauss() * 0.062f, center.y + gauss() * 0.052f);
            p.x = clampf(p.x, -0.82f, 0.82f);
            p.y = clampf(p.y, -0.42f, 0.40f);
            attrs.push_back({p, true});
        }
    }
    // Initial trunk: space colonisation needs nodes within influence distance of the
    // canopy attractors. A short curved trunk gives the root system a starting stem.
    nodes.push_back({root, 0.02f, 0.0f, -1, 0});
    {
        const int trunkSteps = 10;
        Vec2 top(0.012f, -0.105f);
        Vec2 prev = root;
        for (int s = 1; s <= trunkSteps; ++s) {
            float t = static_cast<float>(s) / trunkSteps;
            Vec2 p(root.x + (top.x - root.x) * t + 0.018f * std::sin(t * 5.5f), root.y + (top.y - root.y) * t);
            (void)prev;
            int parent = static_cast<int>(nodes.size()) - 1;
            nodes.push_back({p, 0.02f, 0.0f, parent, s});
            prev = p;
        }
    }
    const float stepLen = 0.0155f;
    const float di2 = 0.36f * 0.36f;
    const float dk2 = 0.036f * 0.036f;
    std::vector<Vec2> votes;
    int maxIter = 190;
    float lastBirth = 0.0f;
    for (int iter = 0; iter < maxIter; ++iter) {
        votes.assign(nodes.size(), Vec2(0, 0));
        bool any = false;
        for (auto& at : attrs) {
            if (!at.active) continue;
            int best = -1; float bestD = 1e9f;
            for (int i = 0; i < (int)nodes.size(); ++i) {
                float dx = at.p.x - nodes[i].p.x, dy = at.p.y - nodes[i].p.y;
                float d2 = dx * dx + dy * dy;
                if (d2 < bestD) { bestD = d2; best = i; }
            }
            if (best < 0) continue;
            if (bestD < dk2) { at.active = false; continue; }
            if (bestD < di2) {
                float d = std::sqrt(bestD);
                votes[best].x += (at.p.x - nodes[best].p.x) / d;
                votes[best].y += (at.p.y - nodes[best].p.y) / d;
                any = true;
            }
        }
        if (!any) break;
        int oldCount = static_cast<int>(nodes.size());
        int added = 0;
        for (int i = 0; i < oldCount; ++i) {
            float vx = votes[i].x, vy = votes[i].y;
            float l = std::sqrt(vx * vx + vy * vy);
            if (l < 1e-4f) continue;
            Vec2 np(nodes[i].p.x + vx / l * stepLen, nodes[i].p.y + vy / l * stepLen);
            if (np.y > 0.40f || std::fabs(np.x) > 0.80f) continue;
            float birth = static_cast<float>(iter + 1);
            nodes.push_back({np, 0.01f, birth, i, nodes[i].depth + 1});
            lastBirth = std::max(lastBirth, birth);
            added++;
        }
        if (added == 0) break;
        if (nodes.size() > 4000) break;
    }
    // Pipe-model thickening: widths follow the number of descendant tips.
    int n = static_cast<int>(nodes.size());
    std::vector<int> children(n, 0);
    for (int i = 1; i < n; ++i) children[nodes[i].parent]++;
    std::vector<float> leaves(n, 0.0f);
    for (int i = n - 1; i >= 0; --i) {
        if (children[i] == 0) leaves[i] = 1.0f;
        if (nodes[i].parent >= 0) leaves[nodes[i].parent] += leaves[i];
    }
    float maxLeaves = 1.0f;
    for (float l : leaves) maxLeaves = std::max(maxLeaves, l);
    for (int i = 0; i < n; ++i) {
        float f = std::sqrt(leaves[i] / maxLeaves);
        nodes[i].width = 0.0026f + 0.025f * f;
    }
    maxBirth = std::max(1.0f, lastBirth);
    for (int i = 1; i < n; ++i) {
        int p = nodes[i].parent;
        TreeSegment s;
        s.a = nodes[p].p; s.b = nodes[i].p;
        s.width = nodes[i].width;
        s.birth = nodes[i].birth;
        s.depth = nodes[i].depth;
        segments.push_back(s);
    }
    // Blossoms: flowers at branch tips plus occasional buds along boughs.
    for (int i = 1; i < n; ++i) {
        bool tip = children[i] == 0;
        float h = rnd();
        if (tip || (h > 0.86f && nodes[i].depth > 2)) {
            Blossom b;
            b.p = nodes[i].p;
            b.size = tip ? (0.012f + 0.013f * rnd()) : (0.006f + 0.006f * rnd());
            b.birth = nodes[i].birth + (tip ? 5.0f : 1.0f);
            b.hue = rnd();
            b.sparkle = rnd();
            blossoms.push_back(b);
        }
    }
}

// ===========================================================================
// Prism Splat Blossom template
// ===========================================================================
void SplatRosette::build(uint32_t seed) {
    splats.clear();
    uint32_t rng = seed ? seed : 424242u;
    auto rnd = [&]() {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng & 0xFFFFFF) / 16777216.0f;
    };
    const int rings = 5;
    const int counts[rings] = {13, 11, 9, 7, 5};
    const float elevDeg[rings] = {-6.f, 15.f, 36.f, 58.f, 80.f};
    const float lengths[rings] = {1.26f, 1.19f, 1.06f, 0.90f, 0.70f};
    const float widths[rings] = {0.27f, 0.26f, 0.245f, 0.215f, 0.17f};
    const int US = 17, VS = 5;
    for (int r = 0; r < rings; ++r) {
        int count = counts[r];
        float el = elevDeg[r] * kPi / 180.0f;
        float ringOffset = r * 0.37f;
        for (int k = 0; k < count; ++k) {
            float az = kTau * k / count + ringOffset;
            float ca = std::cos(az), sa = std::sin(az);
            Vec3 D(std::cos(el) * ca, std::cos(el) * sa, std::sin(el));
            Vec3 S(-sa, ca, 0.0f);
            Vec3 N = normalize(cross(S, D));
            float L = lengths[r];
            float W = widths[r];
            float curl = 0.14f + 0.12f * rnd();
            float petalHue = r * 0.17f + 0.08f * rnd();
            for (int iu = 0; iu < US; ++iu) {
                float u = 0.06f + 0.92f * (iu + 0.5f) / US;
                float shape = std::sin(kPi * std::pow(u, 0.82f)) * (1.0f - 0.22f * u);
                float halfW = W * shape;
                Vec3 center = D * (u * L) + N * (curl * 0.35f * std::sin(u * kPi) * 0.5f - 0.10f * u * u);
                for (int iv = 0; iv < VS; ++iv) {
                    float s = ((iv + 0.5f) / VS * 2.0f - 1.0f);
                    s += (rnd() - 0.5f) * 0.12f;
                    s = clampf(s, -1.05f, 1.05f);
                    Vec3 pos = center + S * (s * halfW) + N * (0.11f * (1.0f - s * s) * shape);
                    Vec3 tangent = normalize(D + N * (curl * 0.35f * std::cos(u * kPi) * 1.4f - 0.20f * u));
                    Vec3 across = normalize(S + N * (-0.22f * s * shape));
                    float rLong = (0.085f + 0.03f * shape) * (0.85f + 0.3f * rnd());
                    float rShort = (0.038f + 0.018f * shape) * (0.85f + 0.3f * rnd());
                    SplatTemplate sp;
                    sp.pos = pos;
                    sp.axisU = tangent * rLong;
                    sp.axisV = across * rShort;
                    sp.opacity = clampf(0.28f + 0.32f * (1.0f - std::fabs(s)) + 0.18f * shape, 0.18f, 0.72f);
                    sp.hue = clampf(petalHue + 0.28f * u + 0.05f * s, 0.0f, 1.0f);
                    sp.glow = 0.35f + 0.25f * shape + 0.2f * rnd();
                    sp.emissive = (rnd() > 0.90f ? 0.8f : 0.0f) + 0.12f * shape;
                    splats.push_back(sp);
                }
            }
            // A bright core splat near each petal root.
            SplatTemplate core;
            core.pos = D * 0.09f;
            core.axisU = D * 0.075f;
            core.axisV = S * 0.055f;
            core.opacity = 0.55f;
            core.hue = petalHue + 0.9f;
            core.glow = 0.9f;
            core.emissive = 0.7f;
            splats.push_back(core);
        }
    }
    // Sparkle splats spiralling around the rosette.
    for (int i = 0; i < 520; ++i) {
        float a = rnd() * kTau;
        float rad = 0.35f + 1.45f * std::pow(rnd(), 0.7f);
        float z = (rnd() - 0.35f) * 1.2f;
        Vec3 pos(std::cos(a) * rad, std::sin(a) * rad, z);
        Vec3 u(std::cos(a + 1.2f), std::sin(a + 1.2f), 0.35f * (rnd() - 0.5f));
        Vec3 v(-std::sin(a + 0.4f), std::cos(a + 0.4f), 0.2f * (rnd() - 0.5f));
        float sz = 0.015f + 0.035f * std::pow(rnd(), 2.0f);
        SplatTemplate sp;
        sp.pos = pos;
        sp.axisU = normalize(u) * sz;
        sp.axisV = normalize(v) * (sz * (0.35f + 0.5f * rnd()));
        sp.opacity = 0.45f + 0.45f * rnd();
        sp.hue = rnd();
        sp.glow = 0.8f + 0.5f * rnd();
        sp.emissive = 0.8f;
        splats.push_back(sp);
    }
}

// ===========================================================================
// Procedural textures
// ===========================================================================
static inline float hash3(int x, int y, int z, uint32_t seed = 0) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u
               + static_cast<uint32_t>(z) * 2147483647u + seed * 97u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / 16777216.0f;
}
static inline float noise3(const Vec3& p, uint32_t seed = 0) {
    int ix = static_cast<int>(std::floor(p.x)), iy = static_cast<int>(std::floor(p.y)), iz = static_cast<int>(std::floor(p.z));
    float fx = p.x - ix, fy = p.y - iy, fz = p.z - iz;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz);
    float c000 = hash3(ix, iy, iz, seed), c100 = hash3(ix + 1, iy, iz, seed);
    float c010 = hash3(ix, iy + 1, iz, seed), c110 = hash3(ix + 1, iy + 1, iz, seed);
    float c001 = hash3(ix, iy, iz + 1, seed), c101 = hash3(ix + 1, iy, iz + 1, seed);
    float c011 = hash3(ix, iy + 1, iz + 1, seed), c111 = hash3(ix + 1, iy + 1, iz + 1, seed);
    float x00 = c000 + (c100 - c000) * fx, x10 = c010 + (c110 - c010) * fx;
    float x01 = c001 + (c101 - c001) * fx, x11 = c011 + (c111 - c011) * fx;
    float y0 = x00 + (x10 - x00) * fy, y1 = x01 + (x11 - x01) * fy;
    return y0 + (y1 - y0) * fz;
}
static float fbm3(Vec3 p, int octaves, uint32_t seed = 0) {
    float amp = 0.5f, sum = 0.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise3(p, seed + i * 13u);
        norm += amp;
        p = p * 2.03f + Vec3(11.7f, 4.3f, 7.1f);
        amp *= 0.5f;
    }
    return sum / norm;
}

void generateZomeTexture(int w, int h, std::vector<uint8_t>& rgba) {
    rgba.resize(w * h * 4);
    const Vec3 bandN = normalize(Vec3(0.32f, 0.62f, -0.72f));
    const Vec3 sunDir = normalize(Vec3(0.38f, 0.08f, -0.92f));
    const Vec3 sun2Dir = normalize(Vec3(-0.55f, 0.22f, -0.80f));
    struct Star { Vec3 d; float mag; Vec3 col; };
    std::vector<Star> stars;
    for (int i = 0; i < 42; ++i) {
        float z = hash11(i * 3.17f + 1.0f) * 2.0f - 1.0f;
        float a = kTau * hash11(i * 7.31f + 2.0f);
        float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
        Vec3 d(r * std::cos(a), z, r * std::sin(a));
        float m = 0.4f + 1.2f * std::pow(hash11(i * 1.7f + 5.0f), 3.0f);
        Vec3 col = (i % 3 == 0) ? Vec3(1.0f, 0.82f, 0.55f) : ((i % 3 == 1) ? Vec3(0.65f, 0.9f, 1.0f) : Vec3(1.0f, 0.7f, 0.9f));
        stars.push_back({d, m, col});
    }
    for (int y = 0; y < h; ++y) {
        float v = (y + 0.5f) / h;
        for (int x = 0; x < w; ++x) {
            float u = (x + 0.5f) / w;
            float theta = kTau * (u - 0.5f);
            float phi = kPi * (0.5f - v);
            Vec3 d(std::cos(phi) * std::sin(theta), std::sin(phi), -std::cos(phi) * std::cos(theta));
            // Domain-warped nebula clouds.
            Vec3 warp(fbm3(d * 1.7f + Vec3(3.1f, 1.7f, 0.4f), 3, 3),
                      fbm3(d * 1.7f + Vec3(8.2f, 2.1f, 5.3f), 3, 7),
                      fbm3(d * 1.7f + Vec3(1.4f, 6.2f, 2.9f), 3, 11));
            Vec3 q = d * 2.6f + (warp - Vec3(0.5f, 0.5f, 0.5f)) * 2.2f;
            float n1 = fbm3(q + Vec3(1.7f, 9.2f, 0.3f), 5, 21);
            float n2 = fbm3(q * 1.8f + Vec3(5.1f, 2.2f, 8.4f), 4, 31);
            float band = std::exp(-std::pow(dot(d, bandN) / 0.30f, 2.0f));
            float cloudsA = smoothstepf(0.46f, 0.80f, n1);
            float cloudsB = smoothstepf(0.55f, 0.88f, n2);
            Vec3 col(0.004f, 0.006f, 0.020f);
            col.x += cloudsA * (0.018f + 0.055f * band);
            col.y += cloudsA * (0.070f + 0.200f * band);
            col.z += cloudsA * (0.190f + 0.250f * band);
            col.x += cloudsB * (0.270f + 0.060f * band);
            col.y += cloudsB * (0.035f + 0.045f * band);
            col.z += cloudsB * (0.230f + 0.160f * band);
            float veil = std::pow(clampf(1.0f - std::fabs(dot(d, bandN)) * 2.3f, 0.0f, 1.0f), 2.0f) * (0.55f + 0.45f * n2);
            col += Vec3(0.075f, 0.075f, 0.150f) * veil * 0.45f;
            col += Vec3(0.140f, 0.060f, 0.170f) * std::pow(clampf(warp.x * 1.5f - 0.55f, 0.0f, 1.0f), 2.0f) * 0.30f;
            // A warm golden nebula heart and a smaller cyan one.
            float sd = std::acos(clampf(dot(d, sunDir), -1.0f, 1.0f));
            float g1 = std::exp(-sd * sd / 0.028f);
            col += Vec3(1.0f, 0.50f, 0.18f) * g1 * 0.55f * (0.6f + 0.4f * n2);
            float sd2 = std::acos(clampf(dot(d, sun2Dir), -1.0f, 1.0f));
            float g2 = std::exp(-sd2 * sd2 / 0.018f);
            col += Vec3(0.16f, 0.56f, 0.82f) * g2 * 0.38f;
            // Dense star dust along the galactic band.
            float grid = 520.0f;
            int gx = static_cast<int>(std::floor(u * grid)), gy = static_cast<int>(std::floor(v * grid * 0.5f));
            float hs = hash3(gx, gy, 7, 99);
            float star = 0.0f;
            if (hs > 0.990f - 0.004f * band) {
                float jx = hash3(gx, gy, 1, 5) * 0.8f + 0.1f, jy = hash3(gx, gy, 2, 5) * 0.8f + 0.1f;
                float fx = u * grid - gx, fy = v * grid * 0.5f - gy;
                float dx = (fx - jx) * 2.0f, dy = (fy - jy) * 2.0f;
                star = std::exp(-(dx * dx + dy * dy) * 3.5f) * (0.25f + 0.9f * hash3(gx, gy, 3, 5)) * (0.5f + 0.8f * band);
            }
            col += Vec3(0.85f, 0.92f, 1.0f) * star * 0.95f + Vec3(1.0f, 0.8f, 0.6f) * star * 0.28f;
            for (const auto& st : stars) {
                float ang = std::acos(clampf(dot(d, st.d), -1.0f, 1.0f));
                float s = std::exp(-ang * ang / 0.00018f) * st.mag;
                float halo = std::exp(-ang * ang / 0.0014f) * st.mag * 0.22f;
                col += st.col * (s * 1.3f + halo * 0.8f);
            }
            // Soft vignette towards poles to hide equirect pinching.
            col *= 1.0f - 0.25f * std::pow(std::fabs(std::sin(phi)), 6.0f);
            col.x = clampf(col.x, 0.0f, 1.0f); col.y = clampf(col.y, 0.0f, 1.0f); col.z = clampf(col.z, 0.0f, 1.0f);
            // Mild filmic lift and conversion to 8-bit display values (linearised in sky.frag).
            auto enc = [](float c) { return std::pow(c, 1.0f / 2.05f); };
            size_t o = (static_cast<size_t>(y) * w + x) * 4;
            rgba[o + 0] = static_cast<uint8_t>(clampf(enc(col.x), 0.0f, 1.0f) * 255.0f);
            rgba[o + 1] = static_cast<uint8_t>(clampf(enc(col.y), 0.0f, 1.0f) * 255.0f);
            rgba[o + 2] = static_cast<uint8_t>(clampf(enc(col.z), 0.0f, 1.0f) * 255.0f);
            rgba[o + 3] = 255;
        }
    }
}

void generatePatternTexture(int index, int w, int h, std::vector<uint8_t>& rgba) {
    rgba.resize(w * h * 4);
    for (int y = 0; y < h; ++y) {
        float v = (y + 0.5f) / h;
        for (int x = 0; x < w; ++x) {
            float u = (x + 0.5f) / w;
            float X = u * kTau;
            float R = 0, G = 0, B = 0;
            if (index == 0) {
                // Ornate filigree: a sinuous centre ribbon, paired side vines and beaded data dots.
                float cyR = 0.5f + 0.15f * std::sin(3.0f * X);
                float thR = 0.030f + 0.020f * std::sin(2.0f * X + 1.3f) * std::sin(2.0f * X + 1.3f);
                R = 1.0f - smoothstepf(thR * 0.55f, thR, std::fabs(v - cyR));
                // Carve periodic scallops out of the centre ribbon for cut-out ornament.
                float scallop = 0.5f + 0.5f * std::sin(12.0f * X + 0.5f * std::sin(3.0f * X));
                R *= 0.35f + 0.65f * smoothstepf(0.18f, 0.45f, scallop);
                float cyG = 0.5f + 0.26f * std::sin(2.0f * X + 0.8f);
                float thG = 0.020f + 0.014f * std::sin(4.0f * X + 0.4f) * std::sin(4.0f * X + 0.4f);
                float curl = 0.5f + 0.5f * std::sin(5.0f * X + 0.9f);
                G = 1.0f - smoothstepf(thG * 0.5f, thG, std::fabs(v - cyG));
                G *= 0.3f + 0.7f * smoothstepf(0.22f, 0.42f, curl + 0.15f * std::sin(16.0f * X));
                float cyB = 0.5f - 0.17f * std::sin(3.0f * X);
                float beads = std::pow(clampf(0.5f + 0.5f * std::cos(14.0f * X), 0.0f, 1.0f), 2.0f);
                float beadMask = smoothstepf(0.15f, 0.55f, 0.5f + 0.5f * std::sin(14.0f * X));
                B = (1.0f - smoothstepf(0.025f, 0.050f + 0.03f * beads, std::fabs(v - cyB + 0.028f * std::sin(9.0f * X)))) * beadMask;
            } else if (index == 1) {
                // Interlaced lattice band with four repeating medallions.
                float l1 = std::fabs(std::sin(kTau * (4.0f * u + 2.0f * v)));
                float l2 = std::fabs(std::sin(kTau * (4.0f * u - 2.0f * v)));
                R = 1.0f - smoothstepf(0.08f, 0.30f, l1);
                G = 1.0f - smoothstepf(0.08f, 0.30f, l2);
                float cu = (std::fmod(4.0f * u, 1.0f) - 0.5f) * 0.52f;
                float cv = v - 0.5f;
                float d = std::sqrt(cu * cu + cv * cv);
                float ring = 1.0f - smoothstepf(0.025f, 0.07f, std::fabs(d - 0.20f));
                float dot = 1.0f - smoothstepf(0.03f, 0.065f, d);
                float petals = 1.0f - smoothstepf(0.025f, 0.06f, std::fabs(d - 0.31f - 0.04f * std::cos(6.0f * std::atan2(cv, cu))));
                B = std::max(ring, std::max(dot, petals));
                // Knotted bands along top and bottom edges.
                float edge = 1.0f - smoothstepf(0.022f, 0.05f, std::fabs(std::fabs(v - 0.5f) - 0.41f - 0.025f * std::sin(8.0f * X)));
                R = std::max(R, edge * 0.85f);
            } else {
                // Flowing tendrils with a dotted filament.
                float cyR = 0.5f + 0.21f * std::sin(2.0f * X + 0.5f);
                float thR = 0.026f + 0.018f * (0.5f + 0.5f * std::sin(3.0f * X));
                R = 1.0f - smoothstepf(thR * 0.5f, thR, std::fabs(v - cyR));
                float cyG = 0.5f - 0.23f * std::sin(2.0f * X + 1.2f);
                float thG = 0.022f + 0.020f * (0.5f + 0.5f * std::sin(3.0f * X + 1.0f));
                G = 1.0f - smoothstepf(thG * 0.5f, thG, std::fabs(v - cyG));
                float cyB = 0.5f + 0.085f * std::sin(5.0f * X + 2.0f);
                float gate = smoothstepf(-0.2f, 0.3f, std::sin(9.0f * X + 0.7f));
                B = (1.0f - smoothstepf(0.018f, 0.042f, std::fabs(v - cyB))) * (0.25f + 0.75f * gate);
            }
            R = clampf(R, 0.0f, 1.0f); G = clampf(G, 0.0f, 1.0f); B = clampf(B, 0.0f, 1.0f);
            size_t o = (static_cast<size_t>(y) * w + x) * 4;
            rgba[o + 0] = static_cast<uint8_t>(R * 255.0f);
            rgba[o + 1] = static_cast<uint8_t>(G * 255.0f);
            rgba[o + 2] = static_cast<uint8_t>(B * 255.0f);
            rgba[o + 3] = 255;
        }
    }
}

} // namespace microdose
