// 外置关卡：文本格式的解析、校验与目录加载。
#pragma once

#include "core.h"

#include <string>
#include <vector>

namespace game {

enum class Cell : uint8_t { Void = 0, Stone = 1, Wood = 2, Goal = 3 };

enum class BridgeLock : uint8_t { None = 0, Open = 1, Closed = 2 };

struct BridgeDef {
    std::string name;
    std::vector<core::Vec2i> cells;
    bool initially_active = false;
    BridgeLock lock = BridgeLock::None;  // 被按钮触发后是否锁死
};

struct ButtonLink {
    int bridge = -1;
    enum Action : uint8_t {
        Toggle = 0,   // 切换
        Open,         // 设为展开（不锁定）
        Close,        // 设为收回（不锁定）
        LockOpen,     // 展开并锁定
        LockClosed    // 收回并锁定
    } action = Toggle;
};

struct ButtonDef {
    int x = 0, y = 0;
    bool hard = false;            // X 按钮：只有立着才触发
    std::vector<ButtonLink> links;  // 一次可控制多座桥，每座桥动作可不同
};

struct SplitDef {
    int x = 0, y = 0;        // 分裂开关所在格（大方块需竖着站上）
    int ax = 0, ay = 0;      // 小方块 A：默认“灵魂”所在，传送目的地
    int bx = 0, by = 0;      // 小方块 B：传送目的地
};

struct StartState {
    int x = 0, y = 0;
    int dx = 1, dy = 1, dz = 2;
};

struct Level {
    std::string name;
    std::string hint;
    std::string file;
    int w = 0, h = 0;
    std::vector<Cell> cells;
    std::vector<BridgeDef> bridges;
    std::vector<ButtonDef> buttons;
    std::vector<SplitDef> splits;
    std::vector<int> bridge_at;  // 每格所属桥（-1 表示不是桥）
    StartState start;
    bool has_start = false;

    Cell at(int x, int y) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return Cell::Void;
        return cells[size_t(y) * size_t(w) + size_t(x)];
    }
    void set_at(int x, int y, Cell c) {
        if (x >= 0 && y >= 0 && x < w && y < h) cells[size_t(y) * size_t(w) + size_t(x)] = c;
    }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    int bridge_index(const std::string& n) const;
    int bridge_at_cell(int x, int y) const {
        if (!inside(x, y)) return -1;
        if (bridge_at.size() != size_t(w) * size_t(h)) return -1;
        return bridge_at[size_t(y) * size_t(w) + size_t(x)];
    }
    bool base_floor(int x, int y) const {
        Cell c = at(x, y);
        return c == Cell::Stone || c == Cell::Wood || c == Cell::Goal;
    }

    bool validate(std::string* error) const;
};

bool load_level_file(const std::string& path, Level* out, std::string* error);
// 返回目录下所有 *.txt，按文件名排序。无法读取目录时返回空并写 error。
std::vector<Level> load_levels_dir(const std::string& dir, std::string* error);

}  // namespace game
