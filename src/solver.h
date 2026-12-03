// BFS 求解器：用于验证关卡可解性并生成测试用最短路径。
#pragma once

#include "sim.h"

#include <cstddef>
#include <vector>

namespace game {

struct Move {
    enum Kind { Roll, Switch } kind = Roll;
    Dir dir = Dir::PlusX;
};

struct Solution {
    bool found = false;
    std::vector<Move> moves;
    size_t explored = 0;
};

Solution solve_level(const Level& lv, size_t max_states = 2000000);

}  // namespace game
