# 3D 推箱子（Bloxorz 复刻）

用 C++17 + [EGE 25.11](https://xege.org) 从零复刻的 3D 推箱子：一块 1×1×2 的方块在悬浮平台上逐格翻滚，最终要**竖着**落进洞里。

内置 **33 个原版 Bloxorz 关卡**（出生点等细节按原版持续校正），另保留 7 个机制示例关卡在 `levels/demo/`。

3D 部分不是调用现成引擎，而是把 EGE 的窗口像素缓冲当作画布，自己实现透视投影、近平面裁剪、深度缓冲、透视校正纹理与软阴影；EGE 只负责窗口、输入、计时、文字与 PNG。

| 选关（33 关分页） | 原版第 1 关 |
|---|---|
| ![menu](screenshots/menu.png) | ![level](screenshots/level01.png) |
| **翻滚中** | **分裂：两个都传送** |
| ![roll](screenshots/roll.png) | ![split](screenshots/split_form.png) |
| **原版第 29 关：按钮与桥** | **过关** |
| ![bridge](screenshots/bridge.png) | ![win](screenshots/win.png) |

## 当前状态

已完成：

- 1×1×2 方块的站立 / 躺平 / 绕底边 90° 翻滚动画（平滑缓动）
- 虚空掉落、死亡重开、竖着入洞过关
- 石地板、木板（竖着踩会碎，躺着安全）
- 圆形按钮（任意姿态触发）与 X 按钮（只有竖着触发）
- 桥面从靠边地板下侧**翻转 180°**展开/收起；触发时桥面或对应虚空会闪绿（展开）或闪红（收回/锁死）
- 每座桥可配置**无锁 / 锁死展开 / 锁死收回**；按钮支持逐桥动作 `toggle` / `open` / `close` / `lock-open` / `lock-closed`，一个按钮可同时控制多座桥
- **分裂开关**：两个小方块分别传送到两个目的地（A 保留“灵魂”），空格切换、相邻自动合并；小方块只能按圆按钮，不能独自过关
- 选关界面、暂停、过关、步数、提示文字
- 程序化**红黑烟云光晕**背景，主页/弹窗/按钮统一为暗红、黑、橙配色
- 方块改为**锈铁材质**（低对比 + 模糊处理，减轻翻滚时纹理翻转的突兀感）；地板变薄到约 1/6 格高；阴影按平行光方向投射方块轮廓，外层分层羽化并按地板深度裁剪，不会投到虚空里
- 选关**分页**：8 关/页，33 关自动排成 5 页；滚轮、←/→ 和顶部按钮翻页，末页卡片自动居中
- **外置文本关卡**（`levels/*.txt`），带格式校验；33 个原版关卡按原版布局整理，出生点等细节持续校正
- **BFS 求解器**与规则单元测试，33 个原版关卡全部验证可解；7 个机制示例在 `levels/demo/`
- 1280×720 下实测约 **12–13 ms/帧**（含大号 HUD 文字；180 帧平均约 12 ms，约 78–85 fps 余量）
- Windows DPI 感知（125%/150% 缩放下不糊），启动时不再显示 EGE LOGO
- 支持**中文路径/中文目录**：关卡与截图路径按 UTF-8 交给 `std::filesystem::u8path`，命令行参数用宽字符解析
- 近正交固定视角：↑ 对应屏幕上方偏左约 15°，WASD 与方向键一致

尚未实现（下一阶段）：

- 关卡编辑器、音效、可旋转相机
- 1080p 全屏适配（当前 720p；1080p 需再优化光栅化或多线程）

## 构建

环境：Windows + MinGW-w64 GCC 15.3 + EGE 25.11（已装在 `C:\Program Files\RedPanda-Cpp\mingw64153`，即 `graphics.h` + `libgraphics.a`）+ CMake。

```sh
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

产物：

- `build/3dpushbox.exe`：正常游戏（Windows 子系统，无控制台）
- `build/3dpushbox_cli.exe`：控制台版，便于看错误与跑截图/基准
- `build/pushbox_solve.exe`：求解单个关卡
- `build/pushbox_tests.exe`：规则与可解性测试

发布版通过 `-static -static-libgcc -static-libstdc++ -s` 静态链接 MinGW 运行库并剥除符号，
**不再依赖 `libgcc_s_seh-1.dll` / `libstdc++-6.dll` / `libwinpthread-1.dll`**；
`3dpushbox.exe` 约 1.6 MB。拷贝 `3dpushbox.exe` 和 `levels/` 到别的 Windows 10/11 电脑即可运行，无需安装 MinGW。

运行：

```sh
build\3dpushbox.exe
```

程序会依次在 `exe目录/levels`、`exe目录/../levels`、`levels`、`../levels` 中寻找关卡目录，所以从仓库根目录或 `build/` 下运行都可以。

## 操作

| 输入 | 功能 |
|---|---|
| 方向键 / WASD | 翻滚 |
| 空格 | 分裂时切换操控的小方块 |
| R | 重玩当前关 |
| Esc | 暂停 / 返回 |
| 鼠标 | 选关、按钮、暂停菜单 |

## 关卡格式

关卡是纯文本，放在 `levels/*.txt`，按文件名排序。字段与校验规则见 **[docs/level-format.md](docs/level-format.md)**。

最小示例：

```text
name 第一步
hint 方向键滚动，让方块竖着落进洞里

grid 10 7
##########
#S.......#
#........#
#........#
#......O.#
#........#
##########
end
```

`S` 是竖立起点，`O` 是洞，`.` 石地板，`w` 木板，`#` 虚空。桥、按钮、分裂开关写在 `end` 之后：

```text
bridge B 5 1 5 5
bridge C 7 1 7 5 active lock-closed   ; 默认展开，按钮一按永久收回
button round 2 4 B C                  ; 一个按钮同时控制两座桥
button round 3 3 B:close C:open       ; 原版式绝对收回/展开，不锁定
split 7 6 2 4 10 4                    ; 竖着站上 (7,6)：A 传送到 (2,4)，B 传送到 (10,4)
```

| `open` / `close` 动作 | 设为展开/收回，但不锁定，可再次改变 |

## 测试与求解

```sh
build\pushbox_tests.exe levels
build\pushbox_solve.exe levels\01-original.txt
```

求解器会输出操作序列（`R/L/U/D` 滚动，`S` 切换分身）与搜索状态数；测试会验证所有关卡的几何、木板、按钮、桥、洞、分裂/合并规则，并对每关跑一遍 BFS + 表现层状态机确认可解。

开发辅助：

```sh
# 截图：关卡起点 / 关卡菜单 / 过关 / 暂停 / 翻滚中 / 走若干步后
build\3dpushbox_cli.exe --shot 1 screenshots\level01.png
build\3dpushbox_cli.exe --shot-menu screenshots\menu.png
build\3dpushbox_cli.exe --shot-menu-page 5 screenshots\menu_page5.png
build\3dpushbox_cli.exe --shot-win 1 screenshots\win.png
build\3dpushbox_cli.exe --shot-roll 1 R screenshots\roll.png
build\3dpushbox_cli.exe --shot 29 screenshots\bridge.png
build\3dpushbox_cli.exe --shot-after 8 RRUS screenshots\split_form.png

# 渲染基准（隐藏窗口）
build\3dpushbox_cli.exe --bench 180
```

## 架构

```text
src/
  core.h        数学、颜色、帧缓冲、相机（无 GUI 依赖）
  texture.*     程序化纹理图集（石/木/方块/洞/按钮/桥/分裂开关/传送点/洞口描边）
  raster.*      软光栅器：近裁剪、三角形填充、z-buffer、透视校正纹理、UI 圆角
  scene.*       场景绘制：地板、桥、洞、按钮、方块、阴影、背景
  level.*       关卡文本解析与校验
  sim.*         纯规则：翻滚 AABB、支撑、木板、按钮/桥、分裂/合并（无渲染依赖）
  solver.*      BFS 求解器
  game.*        表现层状态机：滚动/掉落/入洞动画、按钮/桥过渡
  platform.*    EGE 封装：窗口、键鼠、计时、文字、PNG
  ui.*          立即模式 UI：卡片、按钮、文字
  app.*         选关/游戏/暂停/过关界面与主循环
tests/          规则测试
tools/          求解器 CLI
levels/         外置关卡（33 个原版关卡）
levels/demo/    7 个机制示例关卡（不会默认加载）
```

规则层（`sim/level/game/solver`）完全不依赖 EGE，因此测试和求解器是纯控制台程序；换渲染后端时只需要替换 `platform` + `raster` 的呈现部分。

## 许可

- 本工程代码的最终许可证尚未确定（请勿在未确认前直接再分发）。
- EGE 25.11 采用 **LGPL 2.1**。当前用 MinGW 静态链接 `libgraphics.a`；对外分发时需要满足 LGPL 的可重链接要求（提供目标文件，或改为链接 EGE DLL）。
