#include "solver.h"

#include <algorithm>
#include <cstdint>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace game {
namespace {

struct Parent {
    std::string key;
    Move move;
};

}  // namespace

Solution solve_level(const Level& lv, size_t max_states) {
    Solution out;
    SimState start = initial_state(lv);
    const std::string start_key = state_key(lv, start);

    std::unordered_set<std::string> seen;
    std::unordered_map<std::string, Parent> parent;
    std::queue<SimState> q;

    seen.reserve(1 << 16);
    q.push(start);

    const Dir dirs[4] = {Dir::PlusX, Dir::MinusX, Dir::PlusY, Dir::MinusY};
    size_t explored = 0;

    auto reconstruct = [&](const std::string& key, const Move& last) {
        std::vector<Move> path;
        path.push_back(last);
        std::string k = key;
        while (k != start_key) {
            auto it = parent.find(k);
            if (it == parent.end()) break;
            path.push_back(it->second.move);
            k = it->second.key;
        }
        std::reverse(path.begin(), path.end());
        return path;
    };

    while (!q.empty()) {
        if (++explored > max_states) break;
        SimState cur = std::move(q.front());
        q.pop();
        std::string key = state_key(lv, cur);

        // 切换分身是免费动作，作为一条额外边
        if (cur.form == Form::Split) {
            SimState sw = cur;
            sw.active ^= 1;
            std::string nk = state_key(lv, sw);
            if (seen.insert(nk).second) {
                parent[nk] = {key, Move{Move::Switch, Dir::PlusX}};
                q.push(std::move(sw));
            }
        }

        for (Dir d : dirs) {
            SimState next = cur;
            StepResult r = step(lv, next, d);
            if (r.kind == StepKind::Win) {
                out.found = true;
                out.moves = reconstruct(key, Move{Move::Roll, d});
                out.explored = explored;
                return out;
            }
            if (!next.alive || next.won) continue;
            std::string nk = state_key(lv, next);
            if (seen.insert(nk).second) {
                parent[nk] = {key, Move{Move::Roll, d}};
                q.push(std::move(next));
            }
        }
    }
    out.explored = explored;
    return out;
}

}  // namespace game
