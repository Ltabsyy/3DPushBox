#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace render {
namespace {

inline float cell_noise(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 255) / 255.0f;
}

inline float hash01(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + 0x9E3779B9u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFFFF) / float(0xFFFFFF);
}

inline float smoothstep01(float a, float b, float x) {
    float t = core::clampf((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float value_noise(float x, float y) {
    int xi = int(std::floor(x)), yi = int(std::floor(y));
    float tx = x - float(xi), ty = y - float(yi);
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    float a = hash01(xi, yi), b = hash01(xi + 1, yi);
    float c = hash01(xi, yi + 1), d = hash01(xi + 1, yi + 1);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

float fbm(float x, float y, int octaves) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += value_noise(x, y) * amp;
        norm += amp;
        x = x * 2.03f + 17.1f;
        y = y * 2.01f - 9.7f;
        amp *= 0.5f;
    }
    return sum / std::max(norm, 1e-5f);
}

game::Game small_roll_view(const game::Game& g, const game::SmallRoll& sr) {
    game::Game view = g;
    view.phase = game::Phase::Rolling;
    view.phase_t = core::clampf(sr.t, 0.0f, sr.dur);
    view.roll_dur = sr.dur;
    view.roll_pivot = sr.pivot;
    view.roll_axis = sr.axis;
    view.roll_block = sr.from;
    return view;
}

core::Vec3 small_roll_center(const game::SmallRoll& sr) {
    const core::Vec3 center{sr.from.x + 0.5f, sr.from.y + 0.5f, 0.5f};
    const float a = core::smoothstep(core::clampf(sr.t / std::max(1e-4f, sr.dur), 0.0f, 1.0f)) *
                    core::kPi * 0.5f;
    const float ca = std::cos(a), sa = std::sin(a);
    core::Vec3 rel = center - sr.pivot;
    const float along = core::dot(rel, sr.axis);
    core::Vec3 perp = rel - sr.axis * along;
    perp.z = 0.0f;
    return sr.pivot + sr.axis * (along * ca + rel.z * sa) + perp +
           core::Vec3{0, 0, -along * sa + rel.z * ca};
}

float death_tile_z(const game::Game& g, int x, int y) {    if (g.phase != game::Phase::Falling) return 0.0f;
    float delay = 0.12f * hash01(x * 17 + 3, y * 23 + 7);
    float p = core::clampf((g.phase_t - g.shatter_start() - delay) / 0.80f, 0.0f, 1.0f);
    float speed = 2.0f + 1.6f * hash01(x * 7 + 1, y * 11 + 9);
    return -p * p * speed;
}

void quad_uv(Rasterizer& r, const core::Vec3 p[4], int tex, float shade, int mode = 0) {
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    r.quad(p, uv, tex, shade, mode);
}

}  // namespace

void SceneRenderer::build_background(int w, int h) {
    if (w == bg_w_ && h == bg_h_) return;
    bg_w_ = w;
    bg_h_ = h;
    bg_.resize(size_t(w) * size_t(h));
    const float inv_w = 1.0f / float(std::max(1, w - 1));
    const float inv_h = 1.0f / float(std::max(1, h - 1));
    for (int y = 0; y < h; ++y) {
        float v = float(y) * inv_h;
        for (int x = 0; x < w; ++x) {
            float u = float(x) * inv_w;

            // 两层低速噪声做域扭曲，形成缓慢翻滚的烟云；噪声只生成一次。
            float n1 = fbm(u * 3.1f + 11.3f, v * 2.7f + 5.1f, 4);
            float n2 = fbm(u * 6.7f - 4.7f, v * 5.3f + 9.2f, 3);
            float wx = u + (n1 - 0.5f) * 0.20f + (n2 - 0.5f) * 0.055f;
            float wy = v + (n2 - 0.5f) * 0.17f + (n1 - 0.5f) * 0.050f;

            float dx = (wx - 0.49f) * 1.42f;
            float dy = (wy - 0.47f) * 1.24f;
            float d2 = dx * dx + dy * dy;
            float smoke = 0.55f * n1 + 0.45f * n2;
            float cloud = smoothstep01(0.28f, 0.80f, smoke);

            // 中央一大团暗红光晕，叠一层更小的橙红热核。
            float glow = std::exp(-d2 * 2.1f) * (0.62f + 0.38f * cloud);
            float core = std::exp(-d2 * 7.0f) * (0.50f + 0.50f * cloud);
            // 横向红色光带，模拟原版背景中部被照亮、上下压黑的感觉。
            float band = std::exp(-std::pow((wy - 0.50f) / 0.30f, 2.0f)) *
                         std::exp(-std::pow((wx - 0.50f) / 0.62f, 4.0f));
            float upper = std::exp(-std::pow((wy - 0.24f) / 0.34f, 2.0f)) *
                          std::exp(-std::pow((wx - 0.50f) / 0.58f, 4.0f));

            float r = 3.0f + 100.0f * glow + 78.0f * core + 28.0f * band * cloud +
                      18.0f * upper * cloud;
            float g = 1.0f + 13.0f * glow + 26.0f * core + 7.0f * band * cloud +
                      4.0f * upper * cloud;
            float b = 2.0f + 6.0f * glow + 7.0f * core + 3.0f * band + 2.0f * upper;

            // 暗部烟尘：低噪声区域压向纯黑，避免整屏均匀发红。
            float dust = smoothstep01(0.18f, 0.62f, fbm(wx * 4.8f + 31.7f, wy * 4.1f - 12.4f, 3));
            float dark = 0.38f + 0.62f * dust;
            r *= dark;
            g *= dark;
            b *= dark;

            float vx = std::fabs(u - 0.5f) * 2.0f;
            float vy = std::fabs(v - 0.5f) * 2.0f;
            float vig = 1.0f - 0.60f * std::pow(std::max(vx, vy), 2.2f);
            float grain = (hash01(x, y) - 0.5f) * 2.0f;
            r = r * vig + grain * 1.1f;
            g = g * vig + grain * 0.35f;
            b = b * vig + grain * 0.35f;

            bg_[size_t(y) * size_t(w) + size_t(x)] =
                core::rgba(int(core::clampf(r, 0, 255)), int(core::clampf(g, 0, 255)),
                           int(core::clampf(b, 0, 255)));
        }
    }
}

void SceneRenderer::menu_background(core::Framebuffer& fb) {
    if (atlas_.px.empty()) atlas_.build();
    build_background(fb.w, fb.h);
    std::memcpy(fb.px, bg_.data(), size_t(fb.w) * size_t(fb.h) * 4);
    fb.clear_depth();
}

void SceneRenderer::render(core::Framebuffer& fb, const game::Level& lv, const game::Game& g) {
    if (atlas_.px.empty()) atlas_.build();
    build_background(fb.w, fb.h);
    std::memcpy(fb.px, bg_.data(), size_t(fb.w) * size_t(fb.h) * 4);
    fb.clear_depth();

    const int span = std::max(lv.w, lv.h);
    core::Vec3 target{lv.w * 0.5f, lv.h * 0.5f, 0.55f};
    // 近正面视角：世界 +Y 投影到屏幕“上偏左约 15°”，+X 投影到右侧。
    // 相机放在 -Y、略微 -X 一侧，和原版 Bloxorz 的观察方向一致。
    float base_dist = 1.08f * float(span) + 2.6f;
    // 远距离 + 窄视场 ≈ 原版的近似正交投影：透视收敛更弱，网格方向更稳定。
    cam_.look(target, core::Vec3{-0.16f, -0.987f, 0.78f}, base_dist * 8.0f, fb.h, 4.8f);
    r_.begin(fb, atlas_, cam_);

    if (g.phase == game::Phase::Falling) {
        draw_floor_shatter(lv, g);
        // 半躺着触发按钮时，让桥的收回/展开先短暂播放；
        // 塌陷一开始桥立即消失，避免收起的桥穿模或展开的桥悬空。
        if (g.phase_t < g.shatter_start()) {
            draw_bridges(lv, g);
            draw_bridge_flashes(lv, g);
        }
        draw_buttons(lv, g);
        draw_specials(lv, g);
        draw_box(lv, g);
        return;
    }

    draw_floor(lv, g);
    draw_bridges(lv, g);
    draw_shadow(lv, g);
    draw_goal(lv, g);
    draw_specials(lv, g);
    draw_buttons(lv, g);
    draw_bridge_flashes(lv, g);
    draw_box(lv, g);
}

bool SceneRenderer::floor_at(const game::Level& lv, const game::Game& g, int x, int y) const {
    if (!lv.inside(x, y)) return false;
    game::Cell c = lv.at(x, y);
    if (c == game::Cell::Goal) return false;
    if (c == game::Cell::Void) {
        int bi = lv.bridge_at_cell(x, y);
        return bi >= 0 && bi < int(g.bridge_anim.size()) && g.bridge_anim[bi] > 0.55f;
    }
    if (c == game::Cell::Wood &&
        g.sim.wood_broken[size_t(y) * size_t(lv.w) + size_t(x)] != 0)
        return false;
    return true;
}

void SceneRenderer::draw_floor(const game::Level& lv, const game::Game& g) {
    const float bottom = -0.17f;
    for (int y = 0; y < lv.h; ++y) {
        for (int x = 0; x < lv.w; ++x) {
            game::Cell c = lv.at(x, y);
            if (c == game::Cell::Void || c == game::Cell::Goal) continue;
            if (c == game::Cell::Wood &&
                g.sim.wood_broken[size_t(y) * size_t(lv.w) + size_t(x)] != 0)
                continue;
            float fx = float(x), fy = float(y);
            const float lift = g.tile_lift(x, y);
            int tex = c == game::Cell::Wood ? TEX_WOOD : TEX_STONE;
            float shade = 0.92f + 0.08f * cell_noise(x, y);
            core::Vec3 p[4] = {{fx, fy, lift}, {fx + 1, fy, lift},
                               {fx + 1, fy + 1, lift}, {fx, fy + 1, lift}};
            quad_uv(r_, p, tex, shade);

            const bool l = !floor_at(lv, g, x - 1, y) && lv.at(x - 1, y) != game::Cell::Goal;
            const bool rr = !floor_at(lv, g, x + 1, y) && lv.at(x + 1, y) != game::Cell::Goal;
            const bool b = !floor_at(lv, g, x, y - 1) && lv.at(x, y - 1) != game::Cell::Goal;
            const bool t = !floor_at(lv, g, x, y + 1) && lv.at(x, y + 1) != game::Cell::Goal;

            if (l) {
                core::Vec3 q[4] = {{fx, fy, lift}, {fx, fy + 1, lift},
                                   {fx, fy + 1, bottom + lift}, {fx, fy, bottom + lift}};
                quad_uv(r_, q, tex, shade * 0.66f);
            }
            if (rr) {
                core::Vec3 q[4] = {{fx + 1, fy, lift}, {fx + 1, fy + 1, lift},
                                   {fx + 1, fy + 1, bottom + lift}, {fx + 1, fy, bottom + lift}};
                quad_uv(r_, q, tex, shade * 0.54f);
            }
            if (b) {
                core::Vec3 q[4] = {{fx, fy, lift}, {fx + 1, fy, lift},
                                   {fx + 1, fy, bottom + lift}, {fx, fy, bottom + lift}};
                quad_uv(r_, q, tex, shade * 0.62f);
            }
            if (t) {
                core::Vec3 q[4] = {{fx, fy + 1, lift}, {fx + 1, fy + 1, lift},
                                   {fx + 1, fy + 1, bottom + lift}, {fx, fy + 1, bottom + lift}};
                quad_uv(r_, q, tex, shade * 0.52f);
            }
        }
    }
}

void SceneRenderer::draw_floor_shatter(const game::Level& lv, const game::Game& g) {
    const float bottom = -0.17f;
    for (int y = 0; y < lv.h; ++y)
        for (int x = 0; x < lv.w; ++x) {
            game::Cell c = lv.at(x, y);
            if (c == game::Cell::Void || c == game::Cell::Goal) continue;
            bool broken_wood =
                c == game::Cell::Wood &&
                g.sim.wood_broken[size_t(y) * size_t(lv.w) + size_t(x)] != 0;
            if (broken_wood && g.fall_wood) {
                // 被踩碎的木板跟着方块一起直直落下。
                float z = g.fall_z;
                float fx = float(x), fy = float(y);
                core::Vec3 top[4] = {{fx, fy, z}, {fx + 1, fy, z},
                                     {fx + 1, fy + 1, z}, {fx, fy + 1, z}};
                quad_uv(r_, top, TEX_WOOD, 0.98f);
                core::Vec3 s0[4] = {{fx, fy, z}, {fx, fy + 1, z},
                                    {fx, fy + 1, z + bottom}, {fx, fy, z + bottom}};
                core::Vec3 s1[4] = {{fx + 1, fy, z}, {fx + 1, fy + 1, z},
                                    {fx + 1, fy + 1, z + bottom}, {fx + 1, fy, z + bottom}};
                core::Vec3 s2[4] = {{fx, fy, z}, {fx + 1, fy, z},
                                    {fx + 1, fy, z + bottom}, {fx, fy, z + bottom}};
                core::Vec3 s3[4] = {{fx, fy + 1, z}, {fx + 1, fy + 1, z},
                                    {fx + 1, fy + 1, z + bottom}, {fx, fy + 1, z + bottom}};
                quad_uv(r_, s0, TEX_WOOD, 0.64f);
                quad_uv(r_, s1, TEX_WOOD, 0.52f);
                quad_uv(r_, s2, TEX_WOOD, 0.60f);
                quad_uv(r_, s3, TEX_WOOD, 0.50f);
                continue;
            }
            if (broken_wood) continue;
            float z = death_tile_z(g, x, y);
            float fx = float(x), fy = float(y);
            int tex = c == game::Cell::Wood ? TEX_WOOD : TEX_STONE;
            float shade = 0.92f + 0.08f * cell_noise(x, y);
            core::Vec3 p4[4] = {{fx, fy, z}, {fx + 1, fy, z},
                                {fx + 1, fy + 1, z}, {fx, fy + 1, z}};
            quad_uv(r_, p4, tex, shade);
            // 每格保持完整，只是以不同延迟/速度竖直下坠。
            core::Vec3 s0[4] = {{fx, fy, z}, {fx, fy + 1, z},
                                {fx, fy + 1, z + bottom}, {fx, fy, z + bottom}};
            core::Vec3 s1[4] = {{fx + 1, fy, z}, {fx + 1, fy + 1, z},
                                {fx + 1, fy + 1, z + bottom}, {fx + 1, fy, z + bottom}};
            core::Vec3 s2[4] = {{fx, fy, z}, {fx + 1, fy, z},
                                {fx + 1, fy, z + bottom}, {fx, fy, z + bottom}};
            core::Vec3 s3[4] = {{fx, fy + 1, z}, {fx + 1, fy + 1, z},
                                {fx + 1, fy + 1, z + bottom}, {fx, fy + 1, z + bottom}};
            quad_uv(r_, s0, tex, shade * 0.66f);
            quad_uv(r_, s1, tex, shade * 0.54f);
            quad_uv(r_, s2, tex, shade * 0.62f);
            quad_uv(r_, s3, tex, shade * 0.52f);
        }
}

void SceneRenderer::draw_goal(const game::Level& lv, const game::Game& g) {
    const float bottom = -0.60f;
    for (int y = 0; y < lv.h; ++y)
        for (int x = 0; x < lv.w; ++x) {
            if (lv.at(x, y) != game::Cell::Goal) continue;
            float x0 = float(x), y0 = float(y), x1 = x0 + 1, y1 = y0 + 1;
            const float lift = g.tile_lift(x, y);
            core::Vec3 wl[4] = {{x0, y0, lift}, {x0, y1, lift},
                                {x0, y1, bottom + lift}, {x0, y0, bottom + lift}};
            core::Vec3 wr[4] = {{x1, y0, lift}, {x1, y1, lift},
                                {x1, y1, bottom + lift}, {x1, y0, bottom + lift}};
            core::Vec3 wb[4] = {{x0, y0, lift}, {x1, y0, lift},
                                {x1, y0, bottom + lift}, {x0, y0, bottom + lift}};
            core::Vec3 wt[4] = {{x0, y1, lift}, {x1, y1, lift},
                                {x1, y1, bottom + lift}, {x0, y1, bottom + lift}};
            quad_uv(r_, wl, TEX_STONE, 0.46f);
            quad_uv(r_, wr, TEX_STONE, 0.46f);
            quad_uv(r_, wb, TEX_STONE, 0.38f);
            quad_uv(r_, wt, TEX_STONE, 0.38f);
            core::Vec3 pb[4] = {{x0, y0, bottom + lift}, {x1, y0, bottom + lift},
                                {x1, y1, bottom + lift}, {x0, y1, bottom + lift}};
            quad_uv(r_, pb, TEX_GOAL, 1.1f);

            // 洞口橙色描边，让目标一眼可见
            const float rw = 0.055f, rz = 0.012f + lift;
            core::Vec3 e0[4] = {{x0, y0, rz}, {x1, y0, rz}, {x1, y0 + rw, rz}, {x0, y0 + rw, rz}};
            core::Vec3 e1[4] = {{x0, y1 - rw, rz}, {x1, y1 - rw, rz}, {x1, y1, rz}, {x0, y1, rz}};
            core::Vec3 e2[4] = {{x0, y0, rz}, {x0 + rw, y0, rz}, {x0 + rw, y1, rz}, {x0, y1, rz}};
            core::Vec3 e3[4] = {{x1 - rw, y0, rz}, {x1, y0, rz}, {x1, y1, rz}, {x1 - rw, y1, rz}};
            quad_uv(r_, e0, TEX_RIM, 1.0f);
            quad_uv(r_, e1, TEX_RIM, 0.9f);
            quad_uv(r_, e2, TEX_RIM, 0.95f);
            quad_uv(r_, e3, TEX_RIM, 0.85f);
        }
}

void SceneRenderer::draw_specials(const game::Level& lv, const game::Game& g) {
    if (lv.splits.empty()) return;
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    auto solid = [&](core::Vec3 a, core::Vec3 b, core::Vec3 c, core::Vec3 d, uint32_t color) {
        core::Vec3 q[4] = {a, b, c, d};
        r_.quad(q, uv, 0, 1.0f, 4, color);
    };
    auto arc = [&](float cx, float cy, float rad, float width, float a0, float a1,
                   uint32_t color, float z) {
        const int seg = 10;
        for (int i = 0; i < seg; ++i) {
            float t0 = a0 + (a1 - a0) * float(i) / seg;
            float t1 = a0 + (a1 - a0) * float(i + 1) / seg;
            float c0 = std::cos(t0), s0 = std::sin(t0);
            float c1 = std::cos(t1), s1 = std::sin(t1);
            float r0 = rad - width * 0.5f, r1 = rad + width * 0.5f;
            solid({cx + c0 * r0, cy + s0 * r0, z},
                  {cx + c1 * r0, cy + s1 * r0, z},
                  {cx + c1 * r1, cy + s1 * r1, z},
                  {cx + c0 * r1, cy + s0 * r1, z}, color);
        }
    };
    const uint32_t dark = core::rgba(43, 45, 48);
    const uint32_t metal = core::rgba(142, 146, 150);
    for (const game::SplitDef& s : lv.splits) {
        float cx = s.x + 0.5f, cy = s.y + 0.5f;
        float z = 0.024f + ((g.phase == game::Phase::Falling)
                                ? death_tile_z(g, s.x, s.y)
                                : g.tile_lift(s.x, s.y));
        // 原版分裂开关是 () 形，不是方形图标。
        arc(cx, cy, 0.30f, 0.105f, 1.75f, 4.53f, dark, z);
        arc(cx, cy, 0.30f, 0.105f, -1.39f, 1.39f, dark, z);
        arc(cx, cy, 0.30f, 0.055f, 1.75f, 4.53f, metal, z + 0.002f);
        arc(cx, cy, 0.30f, 0.055f, -1.39f, 1.39f, metal, z + 0.002f);
    }
}

void SceneRenderer::draw_bridges(const game::Level& lv, const game::Game& g) {
    const float thick = 0.16f;
    auto is_floor = [&](int x, int y) {
        if (!lv.inside(x, y)) return false;
        game::Cell c = lv.at(x, y);
        return c == game::Cell::Stone || c == game::Cell::Wood;
    };
    auto nearest_floor = [&](int x, int y, int& dx, int& dy, int& dist) {
        dist = 0;
        dx = dy = 0;
        // 桥收起时只藏到紧邻的石地板下侧；找不到紧邻地板就保持不可见。
        if (is_floor(x - 1, y)) { dx = -1; dist = 1; }
        else if (is_floor(x + 1, y)) { dx = 1; dist = 1; }
        else if (is_floor(x, y - 1)) { dy = -1; dist = 1; }
        else if (is_floor(x, y + 1)) { dy = 1; dist = 1; }
    };

    for (int y = 0; y < lv.h; ++y)
        for (int x = 0; x < lv.w; ++x) {
            int bi = lv.bridge_at_cell(x, y);
            if (bi < 0 || bi >= int(g.bridge_anim.size())) continue;
            if (g.entry && g.entry_t < game::Game::kEntryMap) continue;
            float a = core::clampf(g.bridge_anim[bi], 0.0f, 1.0f);
            // 收起的桥也要画：薄板收在相邻石地板下侧，边缘能看到第二层。

            int dx = 0, dy = 0, dist = 0;
            nearest_floor(x, y, dx, dy, dist);
            if (dist == 0 && a <= 0.01f) continue;  // 没有可依附的地板时不显示藏板
            if (dx == 0 && dy == 0) dx = -1;  // 展开/翻转中找不到地板时默认从左侧翻
            const bool along_y = (dx != 0);
            float angle = (1.0f - core::smoothstep(a)) * core::kPi;
            // 右侧/下侧支撑时反向旋转，保证整段翻转始终从地板下侧经过，而不是绕到上方。
            if (dx > 0 || dy < 0) angle = -angle;
            const float ca = std::cos(angle), sa = std::sin(angle);
            const float hinge = along_y ? (dx < 0 ? float(x) : float(x + 1))
                                        : (dy < 0 ? float(y) : float(y + 1));
            // 收起时整块薄板收在相邻石地板下方；展开最后回到 z=0。
            // 铰链在薄板下侧棱上，而不是板厚中间；这样翻转始终从地板下侧扫过。
            const float hinge_z = -thick;

            auto tf = [&](float px, float py, float pz) {
                core::Vec3 p;
                if (along_y) {
                    float lx = px - hinge;
                    float lz = pz - hinge_z;
                    p = core::Vec3{hinge + lx * ca + lz * sa, py,
                                   hinge_z - lx * sa + lz * ca};
                } else {
                    float ly = py - hinge;
                    float lz = pz - hinge_z;
                    p = core::Vec3{px, hinge + ly * ca - lz * sa,
                                   hinge_z + ly * sa + lz * ca};
                }
                return p;
            };

            float fx = float(x), fy = float(y);
            const float expand = 1.0f;  // 收起层的可见厚度靠整体外移，不再放大
            auto tp = [&](float px, float py, float pz) {
                px = fx + 0.5f + (px - (fx + 0.5f)) * expand;
                py = fy + 0.5f + (py - (fy + 0.5f)) * expand;
                return tf(px, py, pz);
            };
            core::Vec3 top[4] = {tp(fx, fy, 0), tp(fx + 1, fy, 0), tp(fx + 1, fy + 1, 0),
                                 tp(fx, fy + 1, 0)};
            quad_uv(r_, top, TEX_BRIDGE, 0.95f + 0.10f * a);
            core::Vec3 s0[4] = {tp(fx, fy, 0), tp(fx, fy + 1, 0), tp(fx, fy + 1, -thick),
                                tp(fx, fy, -thick)};
            core::Vec3 s1[4] = {tp(fx + 1, fy, 0), tp(fx + 1, fy + 1, 0),
                                tp(fx + 1, fy + 1, -thick), tp(fx + 1, fy, -thick)};
            core::Vec3 s2[4] = {tp(fx, fy, 0), tp(fx + 1, fy, 0), tp(fx + 1, fy, -thick),
                                tp(fx, fy, -thick)};
            core::Vec3 s3[4] = {tp(fx, fy + 1, 0), tp(fx + 1, fy + 1, 0),
                                tp(fx + 1, fy + 1, -thick), tp(fx, fy + 1, -thick)};
            quad_uv(r_, s0, TEX_BRIDGE, 0.55f);
            quad_uv(r_, s1, TEX_BRIDGE, 0.50f);
            quad_uv(r_, s2, TEX_BRIDGE, 0.48f);
            quad_uv(r_, s3, TEX_BRIDGE, 0.52f);
        }
}

void SceneRenderer::draw_bridge_flashes(const game::Level& lv, const game::Game& g) {
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int y = 0; y < lv.h; ++y)
        for (int x = 0; x < lv.w; ++x) {
            int bi = lv.bridge_at_cell(x, y);
            if (bi < 0 || bi >= int(g.bridge_flash.size())) continue;
            float timer = g.bridge_flash[size_t(bi)];
            if (timer <= 0.0f) continue;
            float fade = core::clampf(timer / 0.55f, 0.0f, 1.0f);
            float pulse = 0.55f + 0.45f * std::sin(g.time * 38.0f);
            uint32_t color = g.bridge_flash_color[size_t(bi)];
            if (!color) continue;
            float fx = float(x), fy = float(y);
            // 外层微光 + 内层实闪，闪烁落在桥面或对应的虚空格上。
            core::Vec3 outer[4] = {{fx - 0.08f, fy - 0.08f, 0.045f},
                                   {fx + 1.08f, fy - 0.08f, 0.045f},
                                   {fx + 1.08f, fy + 1.08f, 0.045f},
                                   {fx - 0.08f, fy + 1.08f, 0.045f}};
            r_.quad(outer, uv, 0, fade * pulse * 0.16f, 4, color);
            core::Vec3 inner[4] = {{fx, fy, 0.055f},
                                   {fx + 1, fy, 0.055f},
                                   {fx + 1, fy + 1, 0.055f},
                                   {fx, fy + 1, 0.055f}};
            r_.quad(inner, uv, 0, fade * pulse * 0.40f, 4, color);
        }
}

void SceneRenderer::draw_buttons(const game::Level& lv, const game::Game& g) {
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const uint32_t dark = core::rgba(43, 45, 48);
    const uint32_t metal = core::rgba(138, 142, 147);
    const uint32_t metal_hi = core::rgba(166, 169, 173);
    const uint32_t accent_on = core::rgba(92, 255, 164);

    auto solid = [&](core::Vec3 a, core::Vec3 b, core::Vec3 c, core::Vec3 d, uint32_t color) {
        core::Vec3 q[4] = {a, b, c, d};
        r_.quad(q, uv, 0, 1.0f, 4, color);
    };

    for (size_t i = 0; i < lv.buttons.size(); ++i) {
        const game::ButtonDef& b = lv.buttons[i];
        float press = i < g.button_press.size() ? g.button_press[i] : 0.0f;
        float cx = b.x + 0.5f, cy = b.y + 0.5f;
        float base_z = (g.phase == game::Phase::Falling)
                           ? death_tile_z(g, b.x, b.y)
                           : g.tile_lift(b.x, b.y);
        float z = base_z + 0.030f - 0.014f * press;
        bool on = g.button_visual(int(i));
        uint32_t top_col = on ? accent_on : metal;
        uint32_t icon_col = on ? core::rgba(40, 150, 95) : dark;

        if (!b.hard) {
            // 实心圆按钮：方形石板上嵌入一个低矮金属圆盘。
            const int seg = 28;
            auto ring = [&](float rad, float zz, uint32_t color) {
                for (int k = 0; k < seg; ++k) {
                    float a0 = 2.0f * core::kPi * float(k) / seg;
                    float a1 = 2.0f * core::kPi * float(k + 1) / seg;
                    solid({cx, cy, zz}, {cx + std::cos(a0) * rad, cy + std::sin(a0) * rad, zz},
                          {cx + std::cos(a1) * rad, cy + std::sin(a1) * rad, zz},
                          {cx + std::cos(a1) * rad, cy + std::sin(a1) * rad, zz}, color);
                }
            };
            // 圆盘侧壁
            for (int k = 0; k < seg; ++k) {
                float a0 = 2.0f * core::kPi * float(k) / seg;
                float a1 = 2.0f * core::kPi * float(k + 1) / seg;
                core::Vec3 p0{cx + std::cos(a0) * 0.34f, cy + std::sin(a0) * 0.34f, base_z};
                core::Vec3 p1{cx + std::cos(a1) * 0.34f, cy + std::sin(a1) * 0.34f, base_z};
                solid(p0, p1, {p1.x, p1.y, z}, {p0.x, p0.y, z}, dark);
            }
            ring(0.34f, z, dark);
            ring(0.30f, z + 0.004f, on ? top_col : metal_hi);
            ring(0.21f, z + 0.008f, on ? top_col : metal);
            ring(0.075f, z + 0.012f, icon_col);
        } else {
            // X 按钮：两根金属斜梁叠成 X。
            auto beam = [&](float ang, float width, uint32_t color, float zz) {
                float dx = std::cos(ang), dy = std::sin(ang);
                float nx = -dy * width, ny = dx * width;
                float len = 0.36f;
                core::Vec3 a{cx - dx * len + nx, cy - dy * len + ny, zz};
                core::Vec3 bb{cx + dx * len + nx, cy + dy * len + ny, zz};
                core::Vec3 c{cx + dx * len - nx, cy + dy * len - ny, zz};
                core::Vec3 d{cx - dx * len - nx, cy - dy * len - ny, zz};
                solid(a, bb, c, d, color);
            };
            beam(core::kPi * 0.25f, 0.16f, dark, z);
            beam(-core::kPi * 0.25f, 0.16f, dark, z);
            beam(core::kPi * 0.25f, 0.105f, on ? top_col : metal_hi, z + 0.004f);
            beam(-core::kPi * 0.25f, 0.105f, on ? top_col : metal, z + 0.004f);
        }
    }
}

void SceneRenderer::draw_block(const game::Game& g, const game::Block& b, bool use_roll,
                               float zoff, float tint, float spin_angle,
                               const core::Vec3& spin_axis, const core::Vec3& spin_center,
                               const core::Vec3& extra_offset, float alpha) {
    auto tf = [&](core::Vec3 p) -> core::Vec3 {
        if (use_roll) {
            core::Vec3 rel = p - g.roll_pivot;
            float along = core::dot(rel, g.roll_axis);
            core::Vec3 perp = rel - g.roll_axis * along;
            perp.z = 0;
            float a = g.roll_angle();
            float ca = std::cos(a), sa = std::sin(a);
            p = g.roll_pivot + g.roll_axis * (along * ca + rel.z * sa) + perp +
                core::Vec3{0, 0, -along * sa + rel.z * ca};
        }
        if (spin_angle != 0.0f) {
            core::Vec3 rel = p - spin_center;
            float ca = std::cos(spin_angle), sa = std::sin(spin_angle);
            p = spin_center + rel * ca +
                core::Vec3{spin_axis.y * rel.z - spin_axis.z * rel.y,
                           spin_axis.z * rel.x - spin_axis.x * rel.z,
                           spin_axis.x * rel.y - spin_axis.y * rel.x} *
                    sa +
                spin_axis * core::dot(spin_axis, rel) * (1.0f - ca);
        }
        p.z += zoff;
        p = p + extra_offset;
        return p;
    };

    const float x0 = float(b.x), x1 = float(b.x + b.dx);
    const float y0 = float(b.y), y1 = float(b.y + b.dy);
    const float z1 = float(b.dz);

    auto add = [&](core::Vec3 p0, core::Vec3 p1, core::Vec3 p2, core::Vec3 p3, int tex,
                   float shade) {
        core::Vec3 p[4] = {tf(p0), tf(p1), tf(p2), tf(p3)};
        if (alpha >= 0.999f) {
            quad_uv(r_, p, tex, shade);
        } else {
            const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            r_.quad(p, uv, tex, shade, 5, core::rgba(255, 255, 255, int(alpha * 255.0f)));
        }
    };

    add({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, TEX_BLOCK, 1.08f * tint);
    add({x1, y0, 0}, {x1, y1, 0}, {x1, y1, z1}, {x1, y0, z1}, TEX_BLOCK, 0.80f * tint);
    add({x0, y0, 0}, {x0, y1, 0}, {x0, y1, z1}, {x0, y0, z1}, TEX_BLOCK, 0.94f * tint);
    add({x0, y1, 0}, {x1, y1, 0}, {x1, y1, z1}, {x0, y1, z1}, TEX_BLOCK, 0.74f * tint);
    add({x0, y0, 0}, {x1, y0, 0}, {x1, y0, z1}, {x0, y0, z1}, TEX_BLOCK, 0.99f * tint);
    // 底面：翻滚时会露出来，补上才不会看到方块内部。
    add({x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}, TEX_BLOCK_BOTTOM, 0.95f * tint);
}

void SceneRenderer::draw_box(const game::Level& lv, const game::Game& g) {
    (void)lv;
    if (g.entry) {
        if (!g.entry_box_visible()) return;
        draw_block(g, g.sim.block, false, g.entry_box_z(), 1.0f);
        return;
    }
    if (g.phase == game::Phase::Falling && g.sim.form == game::Form::Big) {
        if (g.fall_wood) {
            // 踩碎木板导致的死亡不翻滚，直接竖直落下去。
            draw_block(g, g.sim.block, false, g.fall_z, 1.0f);
            return;
        }
        const core::Vec3 d = game::dir_vec(g.fall_dir);
        core::Vec3 axis{-d.y, d.x, 0.0f};
        float alen = std::sqrt(axis.x * axis.x + axis.y * axis.y);
        if (alen > 1e-4f) {
            axis.x /= alen;
            axis.y /= alen;
        }
        core::Vec3 center{g.sim.block.x + g.sim.block.dx * 0.5f,
                          g.sim.block.y + g.sim.block.dy * 0.5f,
                          g.sim.block.dz * 0.5f};
        float spin = g.phase_t * core::kPi * 2.4f;
        core::Vec3 drift = d * (g.phase_t * 1.2f);
        draw_block(g, g.sim.block, false, g.fall_z, 1.0f, spin, axis, center, drift);
        return;
    }
    if (g.split_fx_t > 0.0f) {
        float p = 1.0f - g.split_fx_t / game::Game::kSplitFx;
        // 大方块只向上微移并淡出，不做缩放。
        draw_block(g, g.split_from_block, false, 0.35f * p, 1.0f, 0.0f, {}, {}, {}, 1.0f - p);
        return;
    }
    if (g.sim.form == game::Form::Split) {
        if (g.phase == game::Phase::Falling) {
            int fs = (g.fall_small == 0 || g.fall_small == 1) ? g.fall_small : g.sim.active;
            const core::Vec3 d = game::dir_vec(g.fall_dir);
            core::Vec3 axis{-d.y, d.x, 0.0f};
            float alen = std::sqrt(axis.x * axis.x + axis.y * axis.y);
            if (alen > 1e-4f) {
                axis.x /= alen;
                axis.y /= alen;
            }
            for (int i = 0; i < 2; ++i) {
                game::Block b{g.sim.small[i].x, g.sim.small[i].y, 1, 1, 1};
                if (i != fs) {
                    // 非操控的小方块不单独坠落，跟着它所在的地图格一起下沉。
                    draw_block(g, b, false, death_tile_z(g, b.x, b.y), 0.86f);
                    continue;
                }
                core::Vec3 center{b.x + 0.5f, b.y + 0.5f, 0.5f};
                float spin = g.phase_t * core::kPi * 2.6f;
                core::Vec3 drift = d * (g.phase_t * 1.2f);
                draw_block(g, b, false, g.fall_z, 1.12f, spin, axis, center, drift);
            }
            return;
        }
        // 两个小方块可以同时翻滚，各自拥有独立的动画状态。
        for (int i = 0; i < 2; ++i) {
            const game::SmallRoll& sr = g.small_rolls[i];
            if (sr.active) {
                game::Game view = small_roll_view(g, sr);
                draw_block(view, sr.from, true, 0.0f, 1.0f);
            } else {
                game::Block b{g.sim.small[i].x, g.sim.small[i].y, 1, 1, 1};
                draw_block(g, b, false, 0.0f, 1.0f);
            }
        }
        if (g.soul_frame_t > 0.0f) {
            const core::Camera& cam = r_.camera();
            const game::Small& s = g.sim.small[g.sim.active];
            core::Vec3 c{s.x + 0.5f, s.y + 0.5f, 0.55f};
            if (g.small_rolls[g.sim.active].active)
                c = small_roll_center(g.small_rolls[g.sim.active]);
            auto P = [&](float u, float v) {
                return c + cam.right * u + cam.up * v;
            };
            const uint32_t frame_col = core::rgba(255, 246, 228);
            const float u0 = 0.86f, v0 = 0.68f, th = 0.095f, arm = 0.34f;
            auto bar = [&](core::Vec3 a, core::Vec3 bb, core::Vec3 cc, core::Vec3 dd) {
                core::Vec3 q[4] = {a, bb, cc, dd};
                const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
                r_.quad(q, uv, 0, 1.0f, 4, frame_col);
            };
            bar(P(-u0 - th, -v0), P(-u0, -v0), P(-u0, v0), P(-u0 - th, v0));
            bar(P(-u0, v0 - th), P(-u0 + arm, v0 - th), P(-u0 + arm, v0), P(-u0, v0));
            bar(P(-u0, -v0), P(-u0 + arm, -v0), P(-u0 + arm, -v0 + th), P(-u0, -v0 + th));
            bar(P(u0, -v0), P(u0 + th, -v0), P(u0 + th, v0), P(u0, v0));
            bar(P(u0 - arm, v0 - th), P(u0, v0 - th), P(u0, v0), P(u0 - arm, v0));
            bar(P(u0 - arm, -v0), P(u0, -v0), P(u0, -v0 + th), P(u0 - arm, -v0 + th));
        }
        return;
    }

    float zoff = 0.0f;
    if (g.phase == game::Phase::Falling) zoff = g.fall_z;
    else if (g.phase == game::Phase::Winning || g.phase == game::Phase::Complete)
        zoff = g.win_sink();
    draw_block(g, g.sim.block, g.phase == game::Phase::Rolling, zoff, 1.0f);
}

struct ShadowP2 {
    float x, y;
};

float shadow_cross(const ShadowP2& o, const ShadowP2& a, const ShadowP2& b) {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

std::vector<ShadowP2> shadow_hull(std::vector<ShadowP2> p) {
    std::sort(p.begin(), p.end(), [](const ShadowP2& a, const ShadowP2& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });
    p.erase(std::unique(p.begin(), p.end(), [](const ShadowP2& a, const ShadowP2& b) {
                return a.x == b.x && a.y == b.y;
            }),
            p.end());
    if (p.size() <= 2) return p;
    std::vector<ShadowP2> h(2 * p.size());
    size_t k = 0;
    for (const auto& q : p) {
        while (k >= 2 && shadow_cross(h[k - 2], h[k - 1], q) <= 0.0f) --k;
        h[k++] = q;
    }
    const size_t lower = k + 1;
    for (size_t i = p.size() - 1; i-- > 0;) {
        const ShadowP2& q = p[i];
        while (k >= lower && shadow_cross(h[k - 2], h[k - 1], q) <= 0.0f) --k;
        h[k++] = q;
    }
    h.resize(k - 1);
    return h;
}

std::vector<ShadowP2> shadow_expand(const std::vector<ShadowP2>& h, float amount) {
    if (h.empty()) return h;
    ShadowP2 c{0, 0};
    for (const auto& p : h) {
        c.x += p.x;
        c.y += p.y;
    }
    c.x /= float(h.size());
    c.y /= float(h.size());
    std::vector<ShadowP2> out = h;
    for (auto& p : out) {
        float dx = p.x - c.x, dy = p.y - c.y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > 1e-5f) {
            p.x += dx / len * amount;
            p.y += dy / len * amount;
        }
    }
    return out;
}

void SceneRenderer::shadow_block(const game::Game& g, const game::Block& b, bool use_roll,
                                 float alpha, float zoff) {
    std::vector<ShadowP2> all_pts, base_pts;
    all_pts.reserve(8);
    base_pts.reserve(4);
    for (int i = 0; i <= 1; ++i)
        for (int j = 0; j <= 1; ++j)
            for (int k = 0; k <= 1; ++k) {
                core::Vec3 p{float(b.x + i * b.dx), float(b.y + j * b.dy),
                             k ? float(b.dz) : 0.0f};
                if (use_roll) {
                    core::Vec3 rel = p - g.roll_pivot;
                    float along = core::dot(rel, g.roll_axis);
                    core::Vec3 perp = rel - g.roll_axis * along;
                    perp.z = 0;
                    float a = g.roll_angle();
                    float ca = std::cos(a), sa = std::sin(a);
                    p = g.roll_pivot + g.roll_axis * (along * ca + rel.z * sa) + perp +
                        core::Vec3{0, 0, -along * sa + rel.z * ca};
                }
                p.z += zoff;
                // 平行光从画面后左上方照来：把方块 8 个角沿光线投到地面。
                p.z = std::max(0.0f, p.z);
                ShadowP2 sp{p.x + p.z * 0.42f, p.y + p.z * 0.14f};
                all_pts.push_back(sp);
                if (k == 0) base_pts.push_back(sp);
            }

    std::vector<ShadowP2> full = shadow_hull(std::move(all_pts));
    std::vector<ShadowP2> base = shadow_hull(std::move(base_pts));
    if (full.size() < 3) return;

    auto draw_hull = [&](const std::vector<ShadowP2>& h, float shade) {
        if (h.size() < 3) return;
        for (size_t i = 1; i + 1 < h.size(); ++i) {
            core::Vec3 q[4] = {{h[0].x, h[0].y, 0.02f},
                               {h[i].x, h[i].y, 0.02f},
                               {h[i + 1].x, h[i + 1].y, 0.02f},
                               {h[i + 1].x, h[i + 1].y, 0.02f}};
            quad_uv(r_, q, 0, shade, 3);
        }
    };

    // 两层向外扩散的淡影，制造边缘羽化；远端（投影方向）自然变虚。
    draw_hull(shadow_expand(full, 0.16f), alpha * 0.16f);
    draw_hull(shadow_expand(full, 0.07f), alpha * 0.26f);
    draw_hull(full, alpha * 0.55f);
    // 接触面更实一点，让方块底部和影子连起来。
    draw_hull(base, alpha * 0.22f);
}

void SceneRenderer::draw_shadow(const game::Level& lv, const game::Game& g) {
    (void)lv;
    if (g.entry) {
        if (!g.entry_box_visible()) return;
        shadow_block(g, g.sim.block, false, 0.82f, g.entry_box_z());
        return;
    }
    if (g.split_fx_t > 0.0f) return;
    if (g.sim.form == game::Form::Split) {
        for (int i = 0; i < 2; ++i) {
            game::Block b{g.sim.small[i].x, g.sim.small[i].y, 1, 1, 1};
            float alpha = (i == g.sim.active) ? 0.78f : 0.62f;
            if (g.phase == game::Phase::Falling && i == g.sim.active)
                alpha *= core::clampf(1.0f + g.fall_z * 0.45f, 0.15f, 1.0f);
            const game::SmallRoll& sr = g.small_rolls[i];
            if (sr.active) {
                game::Game view = small_roll_view(g, sr);
                shadow_block(view, sr.from, true, alpha);
            } else {
                shadow_block(g, b, false, alpha);
            }
        }
        return;
    }

    float zoff = 0.0f;
    if (g.phase == game::Phase::Falling) zoff = g.fall_z;
    else if (g.phase == game::Phase::Winning || g.phase == game::Phase::Complete)
        zoff = g.win_sink();
    float alpha = 0.82f;
    if (zoff < 0.0f) alpha = core::clampf(1.0f + zoff * 0.45f, 0.12f, 1.0f) * 0.82f;
    shadow_block(g, g.sim.block, g.phase == game::Phase::Rolling, alpha);
}

}  // namespace render
