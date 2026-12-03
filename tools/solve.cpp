#include "level.h"
#include "solver.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "用法: pushbox_solve <level.txt>\n");
        return 1;
    }
    game::Level lv;
    std::string err;
    if (!game::load_level_file(argv[1], &lv, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    std::printf("level: %s (%dx%d)\n", lv.name.c_str(), lv.w, lv.h);
    game::Solution s = game::solve_level(lv);
    if (!s.found) {
        std::printf("NO SOLUTION (explored %zu)\n", s.explored);
        return 2;
    }
    std::printf("moves: %zu (explored %zu)\n", s.moves.size(), s.explored);
    for (const game::Move& m : s.moves)
        std::putchar(m.kind == game::Move::Switch ? 'S' : "RLUD"[int(m.dir)]);
    std::putchar('\n');
    return 0;
}
