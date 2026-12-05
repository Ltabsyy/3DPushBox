// 软件光栅器：世界空间四边形 -> 近裁剪 -> 透视投影 -> 三角形填充（深度 + 透视校正纹理）。
#pragma once

#include "core.h"
#include "texture.h"

namespace render {

struct ScreenVert {
    float x, y;
    float iz, uiz, viz;
};

class Rasterizer {
public:
    void begin(core::Framebuffer& fb, const Atlas& atlas, const core::Camera& cam);

    // mode: 0 = 不透明纹理, 1 = 径向软阴影, 2 = 方形软阴影, 3 = 投影阴影（用地板深度裁剪），
    //       4 = 纯色叠加（tint 提供颜色，shade 提供透明度），
    //       5 = 带全局透明度的纹理（tint 的 alpha 提供透明度）。后三者不写深度。
    void quad(const core::Vec3 p[4], const float uv[4][2], int tex, float shade, int mode = 0,
              uint32_t tint = 0xFFFFFFFF);

    void fill_rect(const core::Rect& r, uint32_t color, float alpha = 1.0f);
    void fill_round_rect(const core::Rect& r, float radius, uint32_t color, float alpha = 1.0f);
    void stroke_round_rect(const core::Rect& r, float radius, float width, uint32_t color,
                           float alpha = 1.0f);
    void fill_circle(float cx, float cy, float radius, uint32_t color, float alpha = 1.0f);

    core::Framebuffer* fb() { return fb_; }
    const core::Camera& camera() const { return *cam_; }

private:
    void tri(const ScreenVert& a0, const ScreenVert& b0, const ScreenVert& c0, int tex,
             float shade, int mode, uint32_t tint);

    core::Framebuffer* fb_ = nullptr;
    const Atlas* atlas_ = nullptr;
    const core::Camera* cam_ = nullptr;
};

}  // namespace render
