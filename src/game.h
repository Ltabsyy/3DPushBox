// 表现层状态机：把纯规则 step() 包装成滚动/掉落/入洞动画与桥/按钮过渡。
#pragma once

#include "sim.h"

#include <vector>

namespace game {

enum class Phase { Idle, Rolling, Falling, Winning, Complete };

struct SmallRoll {
    bool active = false;
    float t = 0.0f;
    float dur = 0.26f;
    Dir dir = Dir::PlusX;
    core::Vec3 pivot, axis;
    Block from{};
};

struct Game {
    const Level* level = nullptr;
    SimState sim;
    Phase phase = Phase::Idle;
    float phase_t = 0.0f;
    float time = 0.0f;

    float roll_dur = 0.26f;
    Dir roll_dir = Dir::PlusX;
    core::Vec3 roll_pivot;
    core::Vec3 roll_axis;
    Block roll_block;          // 本次翻滚前的大方块
    SmallRoll small_rolls[2];  // 两个小方块各自独立翻滚，允许重叠进行

    float fall_z = 0.0f;
    float fall_vel = 0.0f;
    bool fall_wood = false;
    int fall_small = -1;
    Dir fall_dir = Dir::PlusX;

    float shatter_start() const { return 0.08f; }
    int moves = 0;

    std::vector<float> bridge_anim;
    std::vector<float> bridge_flash;          // 每座桥的闪烁倒计时
    std::vector<uint32_t> bridge_flash_color; // 绿色=展开，红色=收回/被锁
    std::vector<float> button_press;

    // 关卡进场：地块升起 -> 默认桥展开 -> 方块坠落 -> 落地晃动
    bool entry = false;
    float entry_t = 0.0f;
    static constexpr float kEntryMap = 0.82f;
    static constexpr float kEntryBridge = 0.30f;
    static constexpr float kEntryDrop = 0.38f;
    static constexpr float kEntrySettle = 0.28f;

    void start_entry();
    void skip_entry();
    float tile_lift(int x, int y) const;
    float entry_box_z() const;
    bool entry_box_visible() const;

    // 分裂反馈：大方块上移淡出，灵魂小方块短暂 [] 框选。
    Block split_from_block;
    float split_fx_t = 0.0f;
    static constexpr float kSplitFx = 0.34f;
    float soul_frame_t = 0.0f;

    void set_level(const Level* lv);
    void reset();

    bool move(Dir d);          // 同一小方块自身翻滚时拒绝；另一个可并行
    void switch_piece();       // 分身时切换操控的小方块，可在翻滚中切换
    void update(float dt);

    float roll_angle() const;
    float win_sink() const;
    bool button_visual(int index) const;
private:
    void finish_roll();
    void finish_small_roll(int index);
    void flash_step_buttons(const StepResult& r);
    void clear_small_rolls();
};

}  // namespace game
