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
            float base = 116.0f + n * 26.0f;
            float k = 1.0f;
            bevel(x, y, d, k);
            base *= k;
            if (d < 4) base *= 0.82f;
            if (noise2(x, y, 13) > 0.988f) base *= 0.8f;
            put(a, TEX_STONE, x, y, core::rgba(int(base), int(base + 2), int(base + 5)));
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

void blur_tile(Atlas& a, int tex, int radius) {
    if (radius <= 0) return;
    const int ox = (tex & 3) * kTile, oy = (tex >> 2) * kTile;
    std::vector<uint32_t> src(size_t(kTile) * kTile);
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x)
            src[size_t(y) * kTile + x] = a.px[size_t(oy + y) * kAtlasSize + ox + x];
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int rr = 0, gg = 0, bb = 0, n = 0;
            for (int dy = -radius; dy <= radius; ++dy)
                for (int dx = -radius; dx <= radius; ++dx) {
                    int sx = std::min(std::max(x + dx, 0), kTile - 1);
                    int sy = std::min(std::max(y + dy, 0), kTile - 1);
                    uint32_t c = src[size_t(sy) * kTile + sx];
                    rr += int(core::red(c));
                    gg += int(core::green(c));
                    bb += int(core::blue(c));
                    ++n;
                }
            put(a, tex, x, y, core::rgba(rr / n, gg / n, bb / n));
        }
}

void build_block(Atlas& a) {
    auto mixf = [](float x, float y, float t) { return x + (y - x) * t; };
    auto smooth = [](float a0, float b0, float x) {
        float t = core::clampf((x - a0) / (b0 - a0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    for (int y = 0; y < kTile; ++y)
        for (int x = 0; x < kTile; ++x) {
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float fine = noise2(x, y, 31);
            float mid = noise2(x / 3, y / 3, 32);
            float broad = noise2(x / 10, y / 10, 33);
            float base = 52.0f + (fine * 0.30f + mid * 0.42f + broad * 0.28f) * 22.0f;

            // 铸铁底色：偏冷的深灰，夹少量蓝黑氧化斑。
            float r = base * 1.08f, g = base * 0.98f, b = base * 0.90f;
            float oxide = smooth(0.56f, 0.86f, noise2(x / 12 + 40, y / 9 + 3, 34) * 0.68f +
                                                  noise2(x / 4, y / 4, 35) * 0.32f);
            r = mixf(r, 39.0f, oxide * 0.75f);
            g = mixf(g, 43.0f, oxide * 0.75f);
            b = mixf(b, 51.0f, oxide * 0.75f);

            // 大块锈斑：尽量使用低频、低对比的噪声，翻滚时图案翻转不明显。
            float rust_n = noise2(x / 13, y / 9, 36) * 0.62f + noise2(x / 5, y / 4, 37) * 0.26f +
                           noise2(x / 2, y / 2, 38) * 0.12f;
            float patch = noise2(x / 8, y / 15, 39) * 0.72f + noise2(x / 4, y / 10, 40) * 0.28f;
            float rust = smooth(0.55f, 0.80f, rust_n);
            rust = std::max(rust, smooth(0.60f, 0.84f, patch) * 0.58f);
            float rust_tone = noise2(x / 5, y / 5, 41);
            float rr = 60.0f + rust_tone * 26.0f;
            float rg = 26.0f + rust_tone * 14.0f;
            float rb = 14.0f + rust_tone * 7.0f;
            r = mixf(r, rr, rust * 0.86f);
            g = mixf(g, rg, rust * 0.86f);
            b = mixf(b, rb, rust * 0.86f);

            // 稀疏的暗孔，不做高亮噪点，避免滚动时闪出黄色碎斑。
            if (noise2(x, y, 44) > 0.988f) {
                r *= 0.74f;
                g *= 0.72f;
                b *= 0.70f;
            }

            // 均匀的深色磨损边，不保留会随翻转改变方向的斜向高光。
            float k = 1.0f;
            if (d < 3) k *= 0.48f;
            else if (d < 8) k *= 0.72f + (8 - d) * 0.035f;

            r = core::clampf(r * k, 0, 255);
            g = core::clampf(g * k, 0, 255);
            b = core::clampf(b * k, 0, 255);
            put(a, TEX_BLOCK, x, y, core::rgba(int(r), int(g), int(b)));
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
            int d = std::min(std::min(x, kTile - 1 - x), std::min(y, kTile - 1 - y));
            float n = noise2(x / 2, y / 2, 34) * 0.55f + noise2(x, y, 35) * 0.45f;
            float base = 28.0f + n * 12.0f;
            float rust = (noise2(x / 8, y / 7, 46) > 0.62f) ? 1.0f : 0.0f;
            float r = base * (1.0f + rust * 0.52f);
            float g = base * (0.76f + rust * 0.18f);
            float b = base * (0.58f + rust * 0.08f);
            float k = d < 3 ? 0.6f : (d < 7 ? 0.82f : 1.0f);
            put(a, TEX_BLOCK_BOTTOM, x, y,
                core::rgba(int(r * k), int(g * k), int(b * k)));
        }
}

void build_bridge(Atlas& a) {
    for (int y = 0; y < kTile; ++y)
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
    blur_tile(*this, TEX_BLOCK, 3);
    build_bridge(*this);
    build_goal(*this);
    build_rim(*this);
    build_block_bottom(*this);
    blur_tile(*this, TEX_BLOCK_BOTTOM, 1);
}

}  // namespace render
