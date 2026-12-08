# 3D 推箱子（Bloxorz 复刻）

用 C++17 + [EGE 25.11](https://xege.org) 从零复刻的 3D 推箱子：一块 1×1×2 的方块在悬浮平台上逐格翻滚，最终要**竖着**落进洞里。

内置 **33 个原版 Bloxorz 关卡**，关卡是 UTF-8 纯文本，可外部编辑。

| 选关（33 关分页） | 第 1 关 · 开始 |
|---|---|
| ![menu](screenshots/menu.png) | ![level](screenshots/level01.png) |
| **进场：地图升起** | **方块坠落** |
| ![entry](screenshots/entry.png) | ![drop](screenshots/entry_drop.png) |
| **翻滚** | **桥与按钮** |
| ![roll](screenshots/roll.png) | ![bridge](screenshots/bridge.png) |
| **分裂** | **过关** |
| ![split](screenshots/split_form.png) | ![win](screenshots/win.png) |

## 当前状态

### 玩法与关卡

- 1×1×2 方块的站立 / 躺平 / 绕底边 90° 翻滚动画
- 虚空掉落、死亡重开、竖着入洞过关
- 石地板、木板（竖着踩会碎，躺着安全）
- 圆形按钮（任意姿态触发）与 X 按钮（只有竖着触发）
- 桥面可配置无锁 / 锁死展开 / 锁死收回；按钮支持逐桥动作（lock 是内部逻辑，原版锁死效果由 `open`/`close` 组合产生）
- 分裂开关：两个小方块分别传送，A 保留“灵魂”，空格切换、相邻合并
- 33 个原版关卡全部通过求解器与表现层状态机测试
- 关卡名称使用中文短标题，副标题统一为 `Bloxorz Stage NN`
- 机制示例不再单独成关，说明以 `;` 注释保留在对应原版关卡中
- 选关分页：8 关/页，33 关共 5 页；滚轮、←/→ 和按钮翻页，↑/↓ 页内选关，Enter 进入
- 外置文本关卡（`levels/*.txt`），带格式校验
- BFS 求解器、规则测试、截图 / 基准工具

### 当前视觉

- 程序化红黑烟云光晕背景，暗红 / 黑 / 橙 UI
- 锈铁方块，低对比 + 模糊处理
- 薄石板地板（约 1/6 格厚）
- 平行光投影阴影，边缘分层羽化，按地板深度裁剪
- 桥收起时藏在相邻石地板下侧，展开/收起绕下侧棱翻转 180°
- 桥面触发展开绿闪、收回/锁死红闪
- 三种按钮形态：
  - 实心圆盘（圆形按钮）
  - X 形金属斜梁（X 按钮）
  - `()` 形双弧（分裂开关）
- **关卡进场**：地块错峰升起、默认桥最后翻开；地图归正的同一刻方块开始坠落，阴影从出现起持续存在，落地轻微晃动后解锁输入
- **死亡过场**：方块沿掉落方向翻滚坠落；平躺时如果只有一侧失去支撑，会朝空的那一侧翻滚，不会继续向前穿模；两格都悬空时保持原滚动方向；地图每格以不同延迟竖直下坠，按钮与分裂开关随所在格一起下沉，约 1.15 秒后接回进场；半躺在圆按钮上坠落时会短暂触发按钮，桥先播放收回/展开，塌陷开始的同一刻桥立即消失；踩碎木板时不翻滚，碎木板跟方块一起竖直下落；分裂时主动小方块单独翻滚坠落，另一个跟着所在石格一起下沉，若它站在被按钮收回的桥上，则朝桥外翻滚坠落
- **分身反馈**：分裂时大方块向上微移并淡出消失；两个小方块外观一致，分裂/切换时短暂 `[]` 框选灵魂；地图不显示传送落点
- Windows DPI 感知，无 EGE 启动 LOGO
- 中文路径支持

## 视觉路线图

剩余视觉工作按“对整体观感的影响”排序，推荐顺序如下。

### 已完成：关卡进场

- 地图地块从地下错峰升起
- 默认展开的桥在最后翻上来
- 方块从上方坠入出生点
- 落地轻微晃动后解锁输入
- 死亡/重开后也会接回进场动画

### 已完成：死亡与重开

- 方块停止绕旧滚动轴继续转，改为沿掉落方向自由翻滚坠落
- 地图每格保持完整，以不同延迟和速度**竖直下坠**，不旋转、不飞散
- 约 1.15 秒后重开，并接回关卡进场动画

### 已完成：分身视觉反馈

- 分裂触发时大方块向上微移并淡出消失，不做缩小
- 两个小方块稳定后外观完全一致，取消常驻橙色选中环
- 刚分裂和切换分身时，用 `[]` 短暂框住当前灵魂
- 地图不再显示两个传送落点图标

### 已完成：木板与落地细节

- 踩碎木板导致的死亡不再翻滚，方块竖直坠落
- 被踩碎的木板跟着方块一起下落
- 进场时地图归正的同一刻方块开始坠落，去掉空中等待的时间差
- 进场坠落阶段阴影持续存在，并随方块高度按平行光投影移动

### P2：更底层的视觉润色

- 方块纹理朝向：如果翻滚时的纹理突变仍然明显，需要记录方块 3D 朝向并为每个面固定 UV
- 多格桥统一铰链：目前是逐格找相邻地板，按整座桥统一翻转会更连贯
- 阴影、锈斑、光晕强度和 UI 细节继续微调

### 推荐执行顺序

```text
1. 纹理朝向、桥组铰链等底层润色
```

## 构建

环境：Windows + MinGW-w64 GCC 15.3 + EGE 25.11（`graphics.h` + `libgraphics.a`）+ CMake。

```sh
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Release 构建使用 `-static -static-libgcc -static-libstdc++ -s`：

- 不依赖 `libgcc_s_seh-1.dll` / `libstdc++-6.dll` / `libwinpthread-1.dll`
- `build/3dpushbox.exe` 约 1.6 MB
- 拷贝 exe + `levels/` 即可在其他 Windows 10/11 电脑运行

产物：

- `build/3dpushbox.exe`：正常游戏（Windows 子系统）
- `build/3dpushbox_cli.exe`：控制台版，用于看错误、截图、基准
- `build/pushbox_solve.exe`：求解单个关卡
- `build/pushbox_tests.exe`：规则与可解性测试

运行：

```sh
build\3dpushbox.exe
```

程序会依次在 `exe目录/levels`、`exe目录/../levels`、`levels`、`../levels` 中寻找关卡。

## 操作

| 输入 | 功能 |
|---|---|
| 方向键 / WASD | 翻滚 |
| 空格 | 分裂时切换操控的小方块 |
| ↑ / ↓（选关页） | 在当前页 8 关中移动焦点 |
| Enter（选关页） | 进入当前焦点关卡 |
| ← / →（选关页） | 翻页 |
| R | 重玩当前关 |
| Esc | 暂停 / 返回 |
| 鼠标 | 选关、按钮、暂停菜单 |

## 关卡格式

关卡是纯文本，放在 `levels/*.txt`，按文件名排序。完整字段与校验规则见 **[docs/level-format.md](docs/level-format.md)**。

最小示例：

```text
name 开始
hint Bloxorz Stage 01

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

`S` 竖立起点，`O` 洞，`.` 石地板，`w` 木板，`#` 虚空。实体写在 `end` 之后：

```text
bridge B 5 1 5 5
bridge C 7 1 7 5 active lock-closed
button round 2 4 B C
button round 3 3 B:close C:open
split 7 6 2 4 10 4
```

按钮动作支持 `toggle` / `open` / `close` / `lock-open` / `lock-closed`。

## 测试与工具

```sh
build\pushbox_tests.exe levels
build\pushbox_solve.exe levels\15-puzzle.txt
```

开发辅助：

```sh
build\3dpushbox_cli.exe --shot 1 screenshots\level01.png
build\3dpushbox_cli.exe --shot-menu screenshots\menu.png
build\3dpushbox_cli.exe --shot-menu-page 5 screenshots\menu_page5.png
build\3dpushbox_cli.exe --shot-win 1 screenshots\win.png
build\3dpushbox_cli.exe --shot-roll 1 R screenshots\roll.png
build\3dpushbox_cli.exe --shot 29 screenshots\bridge.png
build\3dpushbox_cli.exe --shot-after 8 RRU screenshots\split_form.png
build\3dpushbox_cli.exe --bench 30  # 33 关各跑 30 帧
```

## 架构

```text
src/
  core.h        数学、颜色、帧缓冲、相机
  texture.*     程序化纹理图集
  raster.*      软光栅器：裁剪、z-buffer、纹理、阴影、UI 圆角
  scene.*       背景、地板、桥、洞、按钮、方块、阴影
  level.*       关卡文本解析与校验
  sim.*         纯规则：翻滚、支撑、木板、按钮/桥、分裂/合并
  solver.*      BFS 求解器
  game.*        表现层状态机：翻滚/掉落/入洞、桥/按钮过渡
  platform.*    EGE 封装：窗口、键鼠、计时、文字、PNG
  ui.*          立即模式 UI
  app.*         选关 / 游戏 / 暂停 / 过关与主循环
tests/          规则测试
tools/          求解器 CLI
levels/         33 个原版关卡
docs/           格式说明
```

规则层 `sim / level / game / solver` 不依赖 EGE，测试与求解器是纯控制台程序。

## 许可

- 本工程代码的最终许可证尚未确定（请勿在未确认前直接再分发）。
- EGE 25.11 采用 **LGPL 2.1**。当前用 MinGW 静态链接 `libgraphics.a`；对外分发时需要满足 LGPL 的可重链接要求。
