// 程序化纹理图集：4x4 个 128px 图块，避免外部资源依赖。
#pragma once

#include "core.h"

#include <cstdint>
#include <vector>

namespace render {

enum TexId {
    TEX_STONE = 0,
    TEX_WOOD = 1,
    TEX_BLOCK = 2,
    TEX_PIT = 3,
    TEX_BTN_ROUND = 4,
    TEX_BTN_X = 5,
    TEX_BTN_ROUND_ON = 6,
    TEX_BTN_X_ON = 7,
    TEX_BRIDGE = 8,
    TEX_GOAL = 9,
    TEX_RIM = 10,
    TEX_SPLIT = 11,
    TEX_SPAWN = 12,
    TEX_BLOCK_BOTTOM = 13,
    TEX_COUNT = 14
};

constexpr int kTile = 128;
constexpr int kAtlasSize = 512;

struct Atlas {
    std::vector<uint32_t> px;

    void build();
    inline uint32_t texel(int tex, int x, int y) const {
        int ox = (tex & 3) * kTile, oy = (tex >> 2) * kTile;
        x = x < 0 ? 0 : (x >= kTile ? kTile - 1 : x);
        y = y < 0 ? 0 : (y >= kTile ? kTile - 1 : y);
        return px[size_t(oy + y) * kAtlasSize + ox + x];
    }

    inline uint32_t sample(int tex, float u, float v) const {
        float fx = core::clampf(u, 0.0f, 1.0f) * float(kTile - 1);
        float fy = core::clampf(v, 0.0f, 1.0f) * float(kTile - 1);
        int x0 = int(fx), y0 = int(fy);
        int x1 = x0 + 1 < kTile ? x0 + 1 : kTile - 1;
        int y1 = y0 + 1 < kTile ? y0 + 1 : kTile - 1;
        float ax = fx - float(x0), ay = fy - float(y0);
        uint32_t c00 = texel(tex, x0, y0), c10 = texel(tex, x1, y0);
        uint32_t c01 = texel(tex, x0, y1), c11 = texel(tex, x1, y1);
        float w00 = (1 - ax) * (1 - ay), w10 = ax * (1 - ay);
        float w01 = (1 - ax) * ay, w11 = ax * ay;
        return core::rgba(int(core::red(c00) * w00 + core::red(c10) * w10 + core::red(c01) * w01 +
                              core::red(c11) * w11 + 0.5f),
                          int(core::green(c00) * w00 + core::green(c10) * w10 +
                              core::green(c01) * w01 + core::green(c11) * w11 + 0.5f),
                          int(core::blue(c00) * w00 + core::blue(c10) * w10 +
                              core::blue(c01) * w01 + core::blue(c11) * w11 + 0.5f));
    }
};

}  // namespace render
