// 纯规则层：方块滚动、支撑/虚空、木板、按钮与桥。不依赖渲染或 EGE。
#pragma once

#include "core.h"
#include "level.h"

#include <cstdint>
#include <string>
#include <vector>

namespace game {

enum class Dir { PlusX, MinusX, PlusY, MinusY };

struct Block {
    int x = 0, y = 0;
    int dx = 1, dy = 1, dz = 2;

    bool standing() const { return dz == 2; }
    int cell_count() const { return dx * dy; }
    bool contains(int cx, int cy) const {
        return cx >= x && cy >= y && cx < x + dx && cy < y + dy;
    }
    bool operator==(const Block& o) const {
        return x == o.x && y == o.y && dx == o.dx && dy == o.dy && dz == o.dz;
    }
};

struct Small {
    int x = 0, y = 0;
    bool operator==(const Small& o) const { return x == o.x && y == o.y; }
};

enum class Form : uint8_t { Big = 0, Split = 1 };

inline core::Vec3 dir_vec(Dir d) {
    switch (d) {
        case Dir::PlusX: return {1, 0, 0};
        case Dir::MinusX: return {-1, 0, 0};
        case Dir::PlusY: return {0, 1, 0};
        default: return {0, -1, 0};
    }
}

struct RollGeom {
    core::Vec3 pivot;
    core::Vec3 dir;
};

RollGeom roll_geometry(const Block& b, Dir d);
Block rolled_block(const Block& b, Dir d);

struct SimState {
    Form form = Form::Big;
    Block block;          // 大方块（form == Big 时有效）
    Small small[2];       // 两个 1x1x1（form == Split 时有效）
    int active = 0;       // 当前操控的小方块
    std::vector<uint8_t> bridge_active;
    std::vector<uint8_t> bridge_locked;  // 桥被一次性按钮锁死后不再切换
    std::vector<uint8_t> wood_broken;    // 仅用于渲染
    bool alive = true;
    bool won = false;
};

SimState initial_state(const Level& lv);

enum class StepKind { Ok, Win, Fall };

struct StepResult {
    StepKind kind = StepKind::Ok;
    bool broke_wood = false;
    bool split = false;
    bool merge = false;
    int fall_small = -1;       // 分裂状态下掉落的小方块；-1 表示大方块
    Dir fall_dir = Dir::PlusX;  // 掉落时朝哪一侧翻滚
    Block from, to;
    std::vector<int> buttons;  // 本次移动实际踩到的按钮
};

// 让方块朝 d 翻滚一次。允许滚出平台（会掉落）。
StepResult step(const Level& lv, SimState& st, Dir d);

// 该格当前是否有支撑（洞算支撑；桥只在展开时算）。
bool solid(const Level& lv, const SimState& st, int x, int y);

inline void toggle_active(SimState& st) {
    if (st.form == Form::Split) st.active ^= 1;
}

// 求解/测试用的状态键（含全部桥展开/锁定状态）。
std::string state_key(const Level& lv, const SimState& st);
}  // namespace game

