#include "texture.h"

#include <cmath>

namespace render {
namespace {

uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float noise2(int x, int y, int seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u +
                 uint32_t(seed) * 362437u;
    return float(hash32(h) & 1023) / 1023.0f;
}

void put(Atlas& a, int tex, int x, int y, uint32_t c) {
    int ox = (tex & 3) * kTile, oy = (tex >> 2) * kTile;
    a.px[size_t(oy + y) * kAtlasSize + ox + x] = c;
}

float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
    float vx = bx - ax, vy = by - ay;
    float wx = px - ax, wy = py - ay;
    float t = (vx * wx + vy * wy) / (vx * vx + vy * vy);
    t = core::clampf(t, 0.0f, 1.0f);
    float dx = px - (ax + vx * t), dy = py - (ay + vy * t);
    return std::sqrt(dx * dx + dy * dy);
}

void bevel(int x, int y, int d, float& k) {
    // d = 到图块边缘的距离；上/左提亮，下/右压暗。
    if (d < 4) k *= 0.55f;
    if (y < 10) k *= 1.0f + (10 - y) * 0.012f;
    if (x < 10) k *= 1.0f + (10 - x) * 0.012f;
    if (y > kTile - 11) k *= 1.0f - (y - (kTile - 11)) * 0.018f;
    if (x > kTile - 11) k *= 1.0f - (x - (kTile - 11)) * 0.018f;
}

void build_stone(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x, y, 11) * 0.55f + noise2(x / 3, y / 3, 12) * 0.45f;
            float base = 104.0f + n * 26.0f;
            float k = 1.0f;
            bevel(x, y, d, k);
            base *= k;
            if (d < 4) base *= 0.82f;
            if (noise2(x, y, 13) > 0.988f) base *= 0.8f;
            put(a, TEX_STONE, x, y, core::rgba(int(base), int(base + 3), int(base + 9)));
        }
}

void build_wood(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            int plank = y / 32;
            float pshade = 0.85f + noise2(0, plank, 21) * 0.25f;
            float grain = std::sin(x * 0.14f + plank * 2.7f) * 2.5f +
                          std::sin(x * 0.05f + plank * 5.1f) * 3.5f;
            float base = (150.0f + noise2(x / 2, y, 22) * 16.0f) * pshade;
            float k = 1.0f;
            bevel(x, y, d, k);
            base *= k;
            if (y % 32 < 2) base *= 0.52f;
            else if (y % 32 < 5) base *= 1.06f;
            put(a, TEX_WOOD, x, y,
                core::rgba(int(base + 34 + grain), int(base * 0.72f + grain * 0.6f),
                           int(base * 0.44f)));
        }
}

void build_block(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x, y, 31) * 0.6f + noise2(x / 4, y / 4, 32) * 0.4f;
            float base = 198.0f + n * 16.0f;
            float r = base, g = base * 0.90f, b = base * 0.70f;
            if (d < 5) {
                r = 142; g = 112; b = 74;
            } else if (d < 8) {
                r += 16; g += 12; b += 6;
            } else {
                if (y < 16) { float e = (16 - y) * 1.6f; r -= e; g -= e; b -= e * 0.7f; }
                if (x < 16) { float e = (16 - x) * 1.6f; r -= e; g -= e; b -= e * 0.7f; }
                if (y > kTile - 18) { float e = (y - (kTile - 18)) * 2.2f; r -= e; g -= e; b -= e * 0.8f; }
                if (x > kTile - 18) { float e = (x - (kTile - 18)) * 2.2f; r -= e; g -= e; b -= e * 0.8f; }
                if (noise2(x, y, 33) > 0.99f) { r *= 0.9f; g *= 0.9f; b *= 0.9f; }
            }
            put(a, TEX_BLOCK, x, y, core::rgba(int(r), int(g), int(b)));
        }
}

void build_pit(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            float dx = (x - 63.5f) / 64.0f, dy = (y - 63.5f) / 64.0f;
            float r2 = dx * dx + dy * dy;
            float glow = std::exp(-r2 * 3.0f);
            put(a, TEX_PIT, x, y,
                core::rgba(int(9 + glow * 70), int(11 + glow * 46), int(20 + glow * 34)));
        }
}

void build_goal(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            float dx = (x - 63.5f) / 64.0f, dy = (y - 63.5f) / 64.0f;
            float r = std::sqrt(dx * dx + dy * dy);
            float ring = std::exp(-(r - 0.72f) * (r - 0.72f) * 90.0f);
            float core = std::exp(-r * r * 4.5f);
            put(a, TEX_GOAL, x, y,
                core::rgba(int(16 + core * 22 + ring * 210), int(18 + core * 12 + ring * 120),
                           int(28 + core * 26 + ring * 30)));
        }
}

void build_button(Atlas& a, int tex, bool cross, bool on) {
    const uint32_t metal0 = core::rgba(76, 84, 98), metal1 = core::rgba(104, 114, 132);
    const uint32_t accent = on ? core::rgba(96, 226, 146) : core::rgba(255, 158, 61);
    const uint32_t accent_dark = on ? core::rgba(48, 150, 96) : core::rgba(190, 104, 30);
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x / 2, y / 2, 41) * 0.12f;
            float k = 1.0f + n;
            if (d < 3) k *= 0.55f;
            else if (d < 8) k *= 0.9f + (8 - d) * 0.025f;
            if (y > kTile - 9) k *= 0.88f;
            uint32_t base = core::mix(metal0, metal1, float(y) / kTile +
                                                           float(x) / kTile * 0.35f);
            base = core::shade(base, k);

            float cx = x + 0.5f, cy = y + 0.5f;
            float icon_d = 0.0f;
            if (cross) {
                icon_d = std::min(seg_dist(cx, cy, 38, 38, 90, 90),
                                  seg_dist(cx, cy, 90, 38, 38, 90)) - 9.0f;
            } else {
                float dx = cx - 64.0f, dy = cy - 64.0f;
                icon_d = std::sqrt(dx * dx + dy * dy) - 34.0f;
            }
            if (icon_d < -2.0f) base = core::shade(accent_dark, 0.9f);
            float cov = core::clampf(0.6f - icon_d, 0.0f, 1.0f);
            if (cov > 0.0f) {
                uint32_t top = core::shade(accent, 1.0f + 0.06f * (1.0f - float(y) / kTile));
                base = core::mix(base, top, cov);
            }
            if (icon_d > 1.0f && icon_d < 6.0f) base = core::shade(base, 0.9f);
            put(a, tex, x, y, base);
        }
}

void build_rim(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x, y, 61) * 0.10f;
            float k = 1.0f + n;
            if (d < 7) k *= 0.78f + d * 0.03f;
            put(a, TEX_RIM, x, y,
                core::rgba(int(252 * k), int(148 * k), int(62 * k)));
        }
}

void build_block_bottom(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            float n = noise2(x / 2, y / 2, 34) * 0.18f + noise2(x, y, 35) * 0.08f;
            float base = 96.0f + n * 26.0f;
            put(a, TEX_BLOCK_BOTTOM, x, y,
                core::rgba(int(base), int(base * 0.84f), int(base * 0.62f)));
        }
}

void build_split(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x, y, 71) * 0.10f;
            float base = 30.0f + n * 30.0f;
            float r = base * 0.8f, g = base * 0.9f, b = base * 1.6f;
            if (d < 5) { r *= 0.55f; g *= 0.55f; b *= 0.7f; }
            // 两个小方块图标
            auto box = [&](int cx, int cy, int half) {
                return std::max(std::abs(x - cx), std::abs(y - cy)) - half;
            };
            int d1 = box(45, 64, 15);
            int d2 = box(83, 64, 15);
            if (d1 < 0) { r = 120; g = 226; b = 255; }
            else if (d1 < 3) { r = 60; g = 140; b = 180; }
            if (d2 < 0) { r = 170; g = 130; b = 255; }
            else if (d2 < 3) { r = 100; g = 70; b = 160; }
            put(a, TEX_SPLIT, x, y, core::rgba(int(r), int(g), int(b)));
        }
}

void build_spawn(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x, y, 72) * 0.08f;
            float base = 24.0f + n * 24.0f;
            float r = base * 0.8f, g = base, b = base * 1.5f;
            if (d < 4) { r *= 0.6f; g *= 0.6f; b *= 0.75f; }
            float dx = float(x) - 63.5f, dy = float(y) - 63.5f;
            float rad = std::sqrt(dx * dx + dy * dy);
            float ring = std::exp(-(rad - 28.0f) * (rad - 28.0f) * 0.9f);
            float core = std::exp(-rad * rad * 0.010f);
            r += ring * 90 + core * 18;
            g += ring * 190 + core * 30;
            b += ring * 220 + core * 40;
            put(a, TEX_SPAWN, x, y, core::rgba(int(r), int(g), int(b)));
        }
}

void build_bridge(Atlas& a) {    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x / 2, y / 2, 51);
            float base = 82.0f + n * 14.0f;
            float r = base, g = base + 4, b = base + 12;
            if (d < 4) { r *= 0.55f; g *= 0.55f; b *= 0.55f; }
            else if (d < 10) { r += 10; g += 12; b += 16; }
            // 中缝上的亮橙色能量线
            if (std::abs(y - 63) < 3 && x > 12 && x < kTile - 12) {
                float t = 1.0f - std::abs(float(y) - 63.0f) / 3.0f;
                r += 120 * t; g += 70 * t; b += 20 * t;
            }
            put(a, TEX_BRIDGE, x, y, core::rgba(int(r), int(g), int(b)));
        }
}

}  // namespace

void Atlas::build() {
    px.assign(size_t(kAtlasSize) * kAtlasSize, core::rgba(0, 0, 0));
    build_stone(*this);
    build_wood(*this);
    build_block(*this);
    build_pit(*this);
    build_button(*this, TEX_BTN_ROUND, false, false);
    build_button(*this, TEX_BTN_X, true, false);
    build_button(*this, TEX_BTN_ROUND_ON, false, true);
    build_button(*this, TEX_BTN_X_ON, true, true);
    build_bridge(*this);
    build_goal(*this);
    build_rim(*this);
    build_split(*this);
    build_spawn(*this);
    build_block_bottom(*this);
}

}  // namespace render
