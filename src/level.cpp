#include "level.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <new>
#include <sstream>

namespace game {
namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

bool parse_int(std::istringstream& ss, int& v) {
    if (!(ss >> v)) return false;
    return true;
}

struct PendingLink {
    std::string name;
    ButtonLink::Action action = ButtonLink::Toggle;
    bool has_action = false;
};

struct PendingButton {
    ButtonDef def;
    std::vector<PendingLink> links;
    bool legacy_sticky = false;
};

bool parse_switch_action(const std::string& s, ButtonLink::Action& out) {
    if (s == "toggle" || s == "t") out = ButtonLink::Toggle;
    else if (s == "open" || s == "o") out = ButtonLink::Open;
    else if (s == "close" || s == "c") out = ButtonLink::Close;
    else if (s == "lock-open" || s == "lockopen" || s == "lo") out = ButtonLink::LockOpen;
    else if (s == "lock-closed" || s == "lockclosed" || s == "lc") out = ButtonLink::LockClosed;
    else return false;
    return true;
}

void flip_vertical(Level& lv) {
    std::vector<Cell> old = lv.cells;
    for (int y = 0; y < lv.h; ++y)
        for (int x = 0; x < lv.w; ++x)
            lv.cells[size_t(lv.h - 1 - y) * size_t(lv.w) + size_t(x)] =
                old[size_t(y) * size_t(lv.w) + size_t(x)];

    lv.start.y = lv.h - lv.start.dy - lv.start.y;
    for (auto& b : lv.bridges)
        for (auto& c : b.cells) c.y = lv.h - 1 - c.y;
    for (auto& b : lv.buttons) b.y = lv.h - 1 - b.y;
    for (auto& s : lv.splits) {
        s.y = lv.h - 1 - s.y;
        s.ay = lv.h - 1 - s.ay;
        s.by = lv.h - 1 - s.by;
    }

    lv.bridge_at.assign(size_t(lv.w) * size_t(lv.h), -1);
    for (size_t i = 0; i < lv.bridges.size(); ++i)
        for (auto c : lv.bridges[i].cells)
            lv.bridge_at[size_t(c.y) * size_t(lv.w) + size_t(c.x)] = int(i);
}

}  // namespace

int Level::bridge_index(const std::string& n) const {
    for (size_t i = 0; i < bridges.size(); ++i)
        if (bridges[i].name == n) return int(i);
    return -1;
}

bool Level::validate(std::string* error) const {
    auto fail = [&](const std::string& msg) {
        if (error) *error = file + ": " + msg;
        return false;
    };
    if (w < 3 || h < 3) return fail("地图尺寸至少 3x3");
    if (w > 40 || h > 40) return fail("地图尺寸过大");
    if (int(cells.size()) != w * h) return fail("地图数据长度不匹配");
    if (!has_start) return fail("缺少起点 S/H/V");
    auto start_cell_ok = [&](int x, int y) {
        return inside(x, y) && at(x, y) == Cell::Stone;
    };
    if (start.dx > 1 || start.dy > 1) {
        for (int i = 0; i < start.dx; ++i)
            for (int j = 0; j < start.dy; ++j)
                if (!start_cell_ok(start.x + i, start.y + j))
                    return fail("起点必须在石地板上（不能是木板或洞）");
    } else if (!start_cell_ok(start.x, start.y)) {
        return fail("起点必须在石地板上（不能是木板或洞）");
    }

    int goals = 0;
    for (Cell c : cells)
        if (c == Cell::Goal) ++goals;
    if (goals == 0) return fail("至少需要一个洞 O");

    for (size_t i = 0; i < bridges.size(); ++i) {
        const auto& b = bridges[i];
        if (b.name.empty()) return fail("桥缺少名字");
        for (size_t j = 0; j < i; ++j)
            if (bridges[j].name == b.name) return fail("桥名重复: " + b.name);
        if (b.cells.empty()) return fail("桥没有格子");
        for (auto c : b.cells) {
            if (!inside(c.x, c.y)) return fail("桥超出地图: " + b.name);
            if (at(c.x, c.y) != Cell::Void)
                return fail("桥必须架在虚空格上: " + b.name);
        }
    }

    for (const auto& b : buttons) {
        if (!inside(b.x, b.y)) return fail("按钮超出地图");
        if (b.links.empty()) return fail("按钮没有绑定任何桥");
        for (const auto& link : b.links)
            if (link.bridge < 0 || link.bridge >= int(bridges.size()))
                return fail("按钮引用了不存在的桥");
        Cell c = at(b.x, b.y);
        if (c != Cell::Stone && c != Cell::Wood) return fail("按钮必须放在地板上");
        if (b.hard && c == Cell::Wood) return fail("X 按钮不能放在木板上");
        if (bridge_at_cell(b.x, b.y) >= 0) return fail("按钮不能放在桥面上");
    }

    for (const auto& s : splits) {
        if (!inside(s.x, s.y) || !inside(s.ax, s.ay) || !inside(s.bx, s.by))
            return fail("分身点超出地图");
        if (at(s.x, s.y) != Cell::Stone) return fail("分裂开关必须放在石地板上");
        auto dest_ok = [&](int x, int y) {
            return base_floor(x, y) && at(x, y) != Cell::Goal;
        };
        if (!dest_ok(s.ax, s.ay) || !dest_ok(s.bx, s.by))
            return fail("分身目的地必须在实地上");
        if (s.ax == s.bx && s.ay == s.by) return fail("两个分身目的地不能相同");
        if (std::abs(s.ax - s.bx) + std::abs(s.ay - s.by) <= 1)
            return fail("两个分身目的地不能相邻（会立刻合并）");
    }
    return true;
}

bool load_level_file(const std::string& path, Level* out, std::string* error) {
    try {
    std::ifstream f(std::filesystem::u8path(path));
    if (!f) {
        if (error) *error = "无法打开关卡: " + path;
        return false;
    }
    Level lv;
    lv.file = path;

    bool in_grid = false;
    int rows_read = 0;
    int grid_w = 0, grid_h = 0;
    std::vector<PendingButton> pending;
    std::string line;
    int lineno = 0;

    auto fail = [&](const std::string& msg) {
        if (error) *error = path + ":" + std::to_string(lineno) + ": " + msg;
        return false;
    };

    while (std::getline(f, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (lineno == 1 && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF)
            line.erase(0, 3);
        std::string t = trim(line);

        if (in_grid) {
            if (t == "end") {
                in_grid = false;
                if (rows_read != grid_h) return fail("地图行数与 grid 声明不一致");
                continue;
            }
            if (t.empty()) {
                // 空行可忽略；但整行都是空格的合法地图行必须保留前导空格。
                if (line.empty()) continue;
            } else if (t[0] == ';') {
                continue;
            }
            if (rows_read >= grid_h) return fail("地图行数过多");
            if (int(line.size()) < grid_w)
                return fail("地图行太短（需要 " + std::to_string(grid_w) + " 列）");
            for (int x = 0; x < grid_w; ++x) {
                char ch = line[size_t(x)];
                Cell c = Cell::Void;
                switch (ch) {
                    case '#': c = Cell::Void; break;
                    case '.': c = Cell::Stone; break;
                    case 'w': case 'W': c = Cell::Wood; break;
                    case 'O': case 'o': c = Cell::Goal; break;
                    case 'S': case 's':
                        c = Cell::Stone;
                        if (lv.has_start) return fail("重复的起点");
                        lv.has_start = true;
                        lv.start = {x, rows_read, 1, 1, 2};
                        break;
                    case 'H':
                        c = Cell::Stone;
                        if (lv.has_start) return fail("重复的起点");
                        lv.has_start = true;
                        lv.start = {x, rows_read, 2, 1, 1};
                        break;
                    case 'V':
                        c = Cell::Stone;
                        if (lv.has_start) return fail("重复的起点");
                        lv.has_start = true;
                        lv.start = {x, rows_read, 1, 2, 1};
                        break;
                    case ' ':
                        c = Cell::Void;
                        break;
                    default: return fail(std::string("未知地图字符 '") + ch + "'");
                }
                lv.cells[size_t(rows_read) * size_t(grid_w) + size_t(x)] = c;
            }
            ++rows_read;
            continue;
        }

        if (t.empty() || t[0] == ';') continue;

        std::istringstream ss(t);
        std::string head;
        ss >> head;
        if (head == "name") {
            std::string rest;
            std::getline(ss, rest);
            lv.name = trim(rest);
        } else if (head == "hint") {
            std::string rest;
            std::getline(ss, rest);
            lv.hint = trim(rest);
        } else if (head == "grid") {
            if (!parse_int(ss, grid_w) || !parse_int(ss, grid_h)) return fail("grid 需要宽高");
            if (grid_w < 3 || grid_h < 3) return fail("地图尺寸至少 3x3");
            if (grid_w > 40 || grid_h > 40) return fail("地图尺寸不能超过 40x40");
            lv.w = grid_w;
            lv.h = grid_h;
            lv.cells.assign(size_t(grid_w) * size_t(grid_h), Cell::Void);
            in_grid = true;
            rows_read = 0;
        } else if (head == "bridge") {
            BridgeDef b;
            int x0, y0, x1, y1;
            if (!(ss >> b.name >> x0 >> y0 >> x1 >> y1)) return fail("bridge 参数不足");
            // 先限制端点，再生成格子，避免巨大跨度造成 OOM/长循环。
            if (x0 < 0 || y0 < 0 || x1 < 0 || y1 < 0 || x0 >= 40 || y0 >= 40 ||
                x1 >= 40 || y1 >= 40)
                return fail("bridge 坐标超出 0..39");
            if (std::abs(x1 - x0) >= 40 || std::abs(y1 - y0) >= 40)
                return fail("bridge 跨度过大");
            std::string flag;
            while (ss >> flag) {
                if (flag == "active" || flag == "on" || flag == "1")
                    b.initially_active = true;
                else if (flag == "lock-open" || flag == "open")
                    b.lock = BridgeLock::Open;
                else if (flag == "lock-closed" || flag == "closed")
                    b.lock = BridgeLock::Closed;
                else if (flag == "toggle")
                    b.lock = BridgeLock::None;
                else
                    return fail("bridge 未知标记: " + flag);
            }
            int ax = std::min(x0, x1), bx = std::max(x0, x1);
            int ay = std::min(y0, y1), by = std::max(y0, y1);
            for (int y = ay; y <= by; ++y)
                for (int x = ax; x <= bx; ++x) b.cells.push_back({x, y});
            lv.bridges.push_back(std::move(b));
        } else if (head == "button") {
            PendingButton p;
            std::string kind;
            if (!(ss >> kind >> p.def.x >> p.def.y)) return fail("button 参数不足");
            if (kind == "x" || kind == "X")
                p.def.hard = true;
            else if (kind == "round" || kind == "o" || kind == "O")
                p.def.hard = false;
            else
                return fail("button 类型必须是 round 或 x");
            std::string token;
            while (ss >> token) {
                if (token == "sticky" || token == "once") {
                    p.legacy_sticky = true;
                    continue;
                }
                PendingLink link;
                size_t colon = token.find(':');
                if (colon != std::string::npos) {
                    link.name = token.substr(0, colon);
                    if (!parse_switch_action(token.substr(colon + 1), link.action))
                        return fail("button 未知动作: " + token.substr(colon + 1));
                    link.has_action = true;
                } else {
                    link.name = token;
                }
                if (link.name.empty()) return fail("button 桥名为空");
                p.links.push_back(std::move(link));
            }
            if (p.links.empty()) return fail("button 至少需要一个桥名");
            pending.push_back(std::move(p));
        } else if (head == "split") {
            SplitDef s;
            int x, y, a, b, c, d;
            if (!(ss >> x >> y >> a >> b)) return fail("split 参数不足");
            s.x = x;
            s.y = y;
            if (ss >> c >> d) {
                s.ax = a; s.ay = b;
                s.bx = c; s.by = d;
            } else {
                // 兼容旧写法：split x y spawnX spawnY（A 留在开关格）
                s.ax = x; s.ay = y;
                s.bx = a; s.by = b;
            }
            lv.splits.push_back(s);
        } else {
            return fail("未知指令: " + head);
        }
    }

    if (in_grid) {
        if (error) *error = path + ": 地图缺少 end";
        return false;
    }
    if (lv.w == 0 || lv.h == 0) {
        if (error) *error = path + ": 缺少 grid";
        return false;
    }
    if (lv.name.empty()) lv.name = std::filesystem::u8path(path).stem().u8string();

    lv.bridge_at.assign(size_t(lv.w) * size_t(lv.h), -1);
    for (size_t i = 0; i < lv.bridges.size(); ++i) {
        for (auto c : lv.bridges[i].cells) {
            if (!lv.inside(c.x, c.y)) {
                if (error) *error = path + ": 桥超出地图";
                return false;
            }
            int& slot = lv.bridge_at[size_t(c.y) * size_t(lv.w) + size_t(c.x)];
            if (slot >= 0) {
                if (error) *error = path + ": 两块桥重叠";
                return false;
            }
            slot = int(i);
        }
    }

    for (auto& p : pending) {
        for (const PendingLink& link : p.links) {
            int idx = lv.bridge_index(link.name);
            if (idx < 0) {
                if (error) *error = path + ": 按钮引用了不存在的桥 '" + link.name + "'";
                return false;
            }
            ButtonLink out;
            out.bridge = idx;
            if (link.has_action) {
                out.action = link.action;
            } else {
                switch (lv.bridges[size_t(idx)].lock) {
                    case BridgeLock::Open: out.action = ButtonLink::LockOpen; break;
                    case BridgeLock::Closed: out.action = ButtonLink::LockClosed; break;
                    default:
                        out.action = (p.legacy_sticky ? ButtonLink::LockOpen
                                                      : ButtonLink::Toggle);
                        break;
                }
            }
            p.def.links.push_back(out);
        }
        lv.buttons.push_back(std::move(p.def));
    }

    // 文本关卡的行号沿用源地图/设计图的“从上到下”；内部世界坐标 +Y 朝屏幕上方，
    // 因此在这里统一翻转一次，让第 0 行显示在画面上方。
    flip_vertical(lv);

    if (!lv.validate(error)) return false;
    *out = std::move(lv);
    return true;
    } catch (const std::bad_alloc&) {
        if (error) *error = path + ": 关卡过大，内存不足";
        return false;
    } catch (const std::exception& e) {
        if (error) *error = path + ": " + e.what();
        return false;
    }
}

std::vector<Level> load_levels_dir(const std::string& dir, std::string* error) {
    std::vector<Level> levels;
    try {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path d = fs::u8path(dir);
    if (!fs::is_directory(d, ec)) {
        if (error) *error = "关卡目录不存在: " + dir;
        return levels;
    }
    std::vector<fs::path> files;
    for (auto& e : fs::directory_iterator(d, ec)) {
        if (!e.is_regular_file()) continue;
        if (e.path().extension() == ".txt") files.push_back(e.path());
    }
    std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) {
        return a.filename().u8string() < b.filename().u8string();
    });
    std::string first_error;
    for (auto& p : files) {
        Level lv;
        std::string err;
        if (load_level_file(p.u8string(), &lv, &err))
            levels.push_back(std::move(lv));
        else if (first_error.empty())
            first_error = err;
    }
    if (levels.empty() && error) *error = first_error.empty() ? "关卡目录为空" : first_error;
    else if (error && !first_error.empty()) *error = first_error;
    return levels;
    } catch (const std::bad_alloc&) {
        levels.clear();
        if (error) *error = "关卡目录过大，内存不足";
        return levels;
    } catch (const std::exception& e) {
        levels.clear();
        if (error) *error = e.what();
        return levels;
    }
}

}  // namespace game
