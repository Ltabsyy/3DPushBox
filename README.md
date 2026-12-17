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
| **自动求解演示** | **暂停与键盘菜单** |
| ![demo](screenshots/demo.png) | ![pause](screenshots/pause.png) |

## 当前状态

### 玩法与关卡

- 1×1×2 方块的站立 / 躺平 / 绕底边 90° 翻滚动画
- 虚空掉落、死亡重开、竖着入洞过关
- 石地板、木板（竖着踩会碎，躺着安全）
- 圆形按钮（任意姿态触发）与 X 按钮（只有竖着触发）
- 桥面可配置无锁 / 锁死展开 / 锁死收回；按钮支持逐桥动作（lock 是内部逻辑，原版锁死效果由 `open`/`close` 组合产生）
- 分裂开关：两个小方块分别传送，A 保留“灵魂”，空格切换、相邻合并；两个小方块各自拥有独立翻滚动画，可在其中一个翻滚时切换并立刻滚另一个
- 自动求解演示：`T` 或游戏顶部“演示 T”按钮播放 BFS 最短解，支持暂停/停止/中途接管
- 33 个原版关卡全部通过求解器与表现层状态机测试
- 关卡名称使用中文短标题，副标题统一为 `Bloxorz Stage NN`
- 机制示例不再单独成关，说明以 `;` 注释保留在对应原版关卡中
- 选关分页：8 关/页，33 关共 5 页；滚轮、←/→ 和按钮翻页，↑/↓ 页内选关，Enter 进入
- 游戏内 Esc 暂停；暂停界面 Esc 继续 / R 重玩；过关界面 Enter 下一关（末关再玩一次）/ R 重玩 / Esc 选关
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

## 未来规划

以下是当前已经确认、尚未完成的方向，按主题整理。

### 玩法与模式

- 区分现有「选关模式」和新「闯关模式」
  - 闯关模式从第 1 关开始连续推进
  - 显示累计步数
  - 过关界面显示用时

### 复检与文档

- 模型复检：DeepSeek-V4.1-Flash 已从 1017 升级到 1214，应重新检查项目
- 增加面向 Agent 开发的文档：开发约定、代码地图、测试 / 截图 / 基准流程、修改与验收清单

### 工具与内容

- 关卡编辑器
- 音效
- 相机支持少量旋转
- 集中帮助信息：操作、机关规则和界面说明统一放到帮助中

### 视觉润色（原路线图 P2）

- 方块纹理朝向：记录方块 3D 朝向，为每个面固定 UV，消除翻滚时的纹理突变
- 多格桥统一铰链：按整座桥统一选择翻转轴，避免逐格翻转的割裂
- 阴影、锈斑、光晕强度和 UI 细节继续微调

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
| 空格 | 分裂时切换操控的小方块；可在其中一个翻滚时切换 |
| ↑ / ↓（选关页） | 在当前页 8 关中移动焦点 |
| Enter（选关页） | 进入当前焦点关卡 |
| ← / →（选关页） | 翻页 |
| R（游戏中 / 暂停 / 过关） | 重玩当前关 |
| T（游戏中 / 过关） | 开始或停止自动求解演示；暂停时需先继续 |
| Esc（游戏中） | 暂停 |
| Esc（暂停） | 继续游戏 |
| Esc（过关） | 返回选关 |
| Enter（过关） | 下一关；末关为“再玩一次” |
| 鼠标 | 选关、按钮、暂停菜单；游戏中和暂停中的选关只提供鼠标按钮 |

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
build\3dpushbox_cli.exe --shot-demo 1 90 screenshots\demo.png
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

- 本项目代码采用 **MIT License**，全文见 [LICENSE](LICENSE)。
- EGE 25.11 采用 **LGPL 2.1**，不属于项目 MIT 许可范围。当前用 MinGW 静态链接 `libgraphics.a`；对外分发时需要满足 LGPL 的可重链接要求。
