#include "raster.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace render {
namespace {

constexpr float kNear = 0.05f;

struct CamVert {
    float x, y, z, u, v;
};

inline uint32_t blend_pixel(uint32_t dst, uint32_t src, float a) {
    if (a <= 0.0f) return dst;
    if (a >= 1.0f) return src;
    float k = 1.0f - a;
    return core::rgba(int(core::red(dst) * k + core::red(src) * a + 0.5f),
                      int(core::green(dst) * k + core::green(src) * a + 0.5f),
                      int(core::blue(dst) * k + core::blue(src) * a + 0.5f));
}

inline float sd_round_box(float px, float py, float cx, float cy, float hw, float hh, float r) {
    float qx = std::fabs(px - cx) - (hw - r);
    float qy = std::fabs(py - cy) - (hh - r);
    float ax = qx > 0.0f ? qx : 0.0f;
    float ay = qy > 0.0f ? qy : 0.0f;
    float outside = std::sqrt(ax * ax + ay * ay);
    float inside = std::min(std::max(qx, qy), 0.0f);
    return outside + inside - r;
}

}  // namespace

void Rasterizer::begin(core::Framebuffer& fb, const Atlas& atlas, const core::Camera& cam) {
    fb_ = &fb;
    atlas_ = &atlas;
    cam_ = &cam;
}

void Rasterizer::quad(const core::Vec3 p[4], const float uv[4][2], int tex, float shade,
                      int mode, uint32_t tint) {
    CamVert in[4];
    for (int i = 0; i < 4; ++i) {
        core::Vec3 r = p[i] - cam_->pos;
        in[i] = {core::dot(r, cam_->right), core::dot(r, cam_->up), core::dot(r, cam_->fwd),
                 uv[i][0], uv[i][1]};
    }

    CamVert poly[8];
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        const CamVert& a = in[i];
        const CamVert& b = in[(i + 1) & 3];
        const bool ia = a.z >= kNear, ib = b.z >= kNear;
        if (ia) poly[n++] = a;
        if (ia != ib) {
            float t = (kNear - a.z) / (b.z - a.z);
            poly[n++] = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, kNear,
                         a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t};
        }
    }
    if (n < 3) return;

    ScreenVert sv[8];
    const float half_w = 0.5f * float(fb_->w);
    const float half_h = 0.5f * float(fb_->h);
    for (int i = 0; i < n; ++i) {
        const float iz = 1.0f / poly[i].z;
        sv[i] = {half_w + cam_->focal * poly[i].x * iz, half_h - cam_->focal * poly[i].y * iz,
                 iz, poly[i].u * iz, poly[i].v * iz};
    }
    for (int i = 1; i + 1 < n; ++i) tri(sv[0], sv[i], sv[i + 1], tex, shade, mode, tint);
}

void Rasterizer::tri(const ScreenVert& a0, const ScreenVert& b0, const ScreenVert& c0, int tex,
                     float shade, int mode, uint32_t tint) {
    ScreenVert a = a0, b = b0, c = c0;
    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-6f) return;
    if (area < 0.0f) {
        std::swap(b, c);
        area = -area;
    }

    int minx = int(std::floor(std::min(a.x, std::min(b.x, c.x))));
    int maxx = int(std::ceil(std::max(a.x, std::max(b.x, c.x))));
    int miny = int(std::floor(std::min(a.y, std::min(b.y, c.y))));
    int maxy = int(std::ceil(std::max(a.y, std::max(b.y, c.y))));
    minx = std::max(minx, 0);
    maxx = std::min(maxx, fb_->w - 1);
    miny = std::max(miny, 0);
    maxy = std::min(maxy, fb_->h - 1);
    if (minx > maxx || miny > maxy) return;

    const float inv_area = 1.0f / area;
    const float inv_iz = 1.0f;  // 占位，保持命名清晰

    // 边函数 e0 = edge(b->c), e1 = edge(c->a), e2 = edge(a->b)
    const float px0 = float(minx) + 0.5f;
    const float py0 = float(miny) + 0.5f;
    float e0_row = (c.x - b.x) * (py0 - b.y) - (c.y - b.y) * (px0 - b.x);
    float e1_row = (a.x - c.x) * (py0 - c.y) - (a.y - c.y) * (px0 - c.x);
    float e2_row = (b.x - a.x) * (py0 - a.y) - (b.y - a.y) * (px0 - a.x);
    const float e0_dx = -(c.y - b.y), e0_dy = (c.x - b.x);
    const float e1_dx = -(a.y - c.y), e1_dy = (a.x - c.x);
    const float e2_dx = -(b.y - a.y), e2_dy = (b.x - a.x);
    (void)inv_iz;

    for (int y = miny; y <= maxy; ++y) {
        float e0 = e0_row, e1 = e1_row, e2 = e2_row;
        uint32_t* row = fb_->px + size_t(y) * fb_->w;
        float* zrow = fb_->zbuf.data() + size_t(y) * fb_->w;
        for (int x = minx; x <= maxx; ++x) {
            if (e0 >= 0.0f && e1 >= 0.0f && e2 >= 0.0f) {
                float w0 = e0 * inv_area, w1 = e1 * inv_area, w2 = e2 * inv_area;
                float iz = w0 * a.iz + w1 * b.iz + w2 * c.iz;
                if (iz > zrow[x]) {
                    float inv = 1.0f / iz;
                    float u = (w0 * a.uiz + w1 * b.uiz + w2 * c.uiz) * inv;
                    float v = (w0 * a.viz + w1 * b.viz + w2 * c.viz) * inv;
                    if (mode == 1) {
                        float dx = u * 2.0f - 1.0f, dy = v * 2.0f - 1.0f;
                        float al = 0.88f * shade *
                                   std::max(0.0f, 1.0f - (dx * dx + dy * dy));
                        if (al > 0.003f) {
                            uint32_t d = row[x];
                            row[x] = core::rgba(int(core::red(d) * (1 - al)),
                                                int(core::green(d) * (1 - al)),
                                                int(core::blue(d) * (1 - al)));
                        }
                    } else if (mode == 2) {
                        // 方形软阴影：边缘 22% 内羽化，内部基本均匀，像平行光投下的影子。
                        float edge = std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v));
                        float s = core::clampf(edge / 0.22f, 0.0f, 1.0f);
                        float al = 0.58f * shade * (s * s * (3.0f - 2.0f * s));
                        if (al > 0.003f) {
                            uint32_t d = row[x];
                            row[x] = core::rgba(int(core::red(d) * (1 - al)),
                                                int(core::green(d) * (1 - al)),
                                                int(core::blue(d) * (1 - al)));
                        }
                    } else if (mode == 3) {
                        // 物理投影阴影：只画在已经写入深度的地板/桥面上，虚空处被裁掉。
                        if (zrow[x] > 0.0f) {
                            float al = 0.55f * shade;
                            uint32_t d = row[x];
                            row[x] = core::rgba(int(core::red(d) * (1 - al)),
                                                int(core::green(d) * (1 - al)),
                                                int(core::blue(d) * (1 - al)));
                        }
                    } else if (mode == 4) {
                        float al = shade * float(core::alpha(tint)) / 255.0f;
                        if (al > 0.003f) row[x] = blend_pixel(row[x], tint, al);
                    } else if (mode == 5) {
                        // 带全局透明度的纹理，用于方块虚化。
                        float al = float(core::alpha(tint)) / 255.0f;
                        if (al > 0.003f) {
                            uint32_t src = core::shade(atlas_->sample(tex, u, v), shade);
                            row[x] = blend_pixel(row[x], src, al);
                            zrow[x] = iz;
                        }
                    } else {
                        row[x] = core::shade(atlas_->sample(tex, u, v), shade);
                        zrow[x] = iz;
                    }
                }
            }
            e0 += e0_dx; e1 += e1_dx; e2 += e2_dx;
        }
        e0_row += e0_dy; e1_row += e1_dy; e2_row += e2_dy;
    }
}

void Rasterizer::fill_rect(const core::Rect& r, uint32_t color, float alpha) {
    int x0 = std::max(0, int(std::floor(r.x)));
    int y0 = std::max(0, int(std::floor(r.y)));
    int x1 = std::min(fb_->w, int(std::ceil(r.right())));
    int y1 = std::min(fb_->h, int(std::ceil(r.bottom())));
    float a = alpha * float(core::alpha(color)) / 255.0f;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = fb_->px + size_t(y) * fb_->w;
        for (int x = x0; x < x1; ++x) row[x] = blend_pixel(row[x], color, a);
    }
}

void Rasterizer::fill_round_rect(const core::Rect& r, float radius, uint32_t color,
                                 float alpha) {
    float hw = r.w * 0.5f, hh = r.h * 0.5f;
    float rad = radius < 0 ? 0 : (radius > std::min(hw, hh) ? std::min(hw, hh) : radius);
    float cx = r.x + hw, cy = r.y + hh;
    int x0 = std::max(0, int(std::floor(r.x)));
    int y0 = std::max(0, int(std::floor(r.y)));
    int x1 = std::min(fb_->w, int(std::ceil(r.right())));
    int y1 = std::min(fb_->h, int(std::ceil(r.bottom())));
    float a0 = alpha * float(core::alpha(color)) / 255.0f;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = fb_->px + size_t(y) * fb_->w;
        for (int x = x0; x < x1; ++x) {
            float d = sd_round_box(float(x) + 0.5f, float(y) + 0.5f, cx, cy, hw, hh, rad);
            float cov = core::clampf(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) row[x] = blend_pixel(row[x], color, a0 * cov);
        }
    }
}

void Rasterizer::stroke_round_rect(const core::Rect& r, float radius, float width,
                                   uint32_t color, float alpha) {
    float hw = r.w * 0.5f, hh = r.h * 0.5f;
    float rad = radius < 0 ? 0 : (radius > std::min(hw, hh) ? std::min(hw, hh) : radius);
    float cx = r.x + hw, cy = r.y + hh;
    int x0 = std::max(0, int(std::floor(r.x - width)));
    int y0 = std::max(0, int(std::floor(r.y - width)));
    int x1 = std::min(fb_->w, int(std::ceil(r.right() + width)));
    int y1 = std::min(fb_->h, int(std::ceil(r.bottom() + width)));
    float a0 = alpha * float(core::alpha(color)) / 255.0f;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = fb_->px + size_t(y) * fb_->w;
        for (int x = x0; x < x1; ++x) {
            float d = sd_round_box(float(x) + 0.5f, float(y) + 0.5f, cx, cy, hw, hh, rad);
            float cov = core::clampf(0.5f - (std::fabs(d) - width * 0.5f), 0.0f, 1.0f);
            if (cov > 0.0f) row[x] = blend_pixel(row[x], color, a0 * cov);
        }
    }
}

void Rasterizer::fill_circle(float cx, float cy, float radius, uint32_t color, float alpha) {
    int x0 = std::max(0, int(std::floor(cx - radius - 1)));
    int y0 = std::max(0, int(std::floor(cy - radius - 1)));
    int x1 = std::min(fb_->w, int(std::ceil(cx + radius + 1)));
    int y1 = std::min(fb_->h, int(std::ceil(cy + radius + 1)));
    float a0 = alpha * float(core::alpha(color)) / 255.0f;
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = fb_->px + size_t(y) * fb_->w;
        for (int x = x0; x < x1; ++x) {
            float dx = float(x) + 0.5f - cx, dy = float(y) + 0.5f - cy;
            float d = std::sqrt(dx * dx + dy * dy) - radius;
            float cov = core::clampf(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) row[x] = blend_pixel(row[x], color, a0 * cov);
        }
    }
}

}  // namespace render
