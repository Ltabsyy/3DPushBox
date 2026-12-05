// 场景渲染：地板、桥、洞、按钮、方块、阴影。
#pragma once

#include "core.h"
#include "game.h"
#include "raster.h"
#include "texture.h"

#include <vector>

namespace render {

class SceneRenderer {
public:
    void render(core::Framebuffer& fb, const game::Level& lv, const game::Game& g);
    void menu_background(core::Framebuffer& fb);

    core::Camera& camera() { return cam_; }
    const Atlas& atlas() const { return atlas_; }

private:
    void build_background(int w, int h);
    void draw_floor(const game::Level& lv, const game::Game& g);
    void draw_floor_shatter(const game::Level& lv, const game::Game& g);
    void draw_goal(const game::Level& lv, const game::Game& g);
    void draw_specials(const game::Level& lv, const game::Game& g);
    void draw_bridges(const game::Level& lv, const game::Game& g);
    void draw_bridge_flashes(const game::Level& lv, const game::Game& g);
    void draw_buttons(const game::Level& lv, const game::Game& g);
    void draw_box(const game::Level& lv, const game::Game& g);
    void draw_block(const game::Game& g, const game::Block& b, bool use_roll, float zoff,
                    float tint, bool active_marker, float roll_override = -1.0f,
                    float spin_angle = 0.0f, const core::Vec3& spin_axis = {},
                    const core::Vec3& spin_center = {},
                    const core::Vec3& extra_offset = {}, float scale = 1.0f,
                    float alpha = 1.0f);
    void draw_shadow(const game::Level& lv, const game::Game& g);
    void shadow_block(const game::Game& g, const game::Block& b, bool use_roll, float alpha,
                      float zoff = 0.0f);
    bool floor_at(const game::Level& lv, const game::Game& g, int x, int y) const;

    Atlas atlas_;
    Rasterizer r_;
    core::Camera cam_;
    std::vector<uint32_t> bg_;
    int bg_w_ = 0, bg_h_ = 0;
    int level_w_ = 0, level_h_ = 0;
};

}  // namespace render
