# 不围棋（NoGo）棋手与棋局管理系统

标准 C11 + CMake 实现的控制台课程设计，并附带可选的 Windows 原生图形界面。
程序用结构体数组管理
`players.txt`（棋手）和 `games.txt`（棋局），支持启动加载、非法记录报告、
增删改及自动保存、手动保存、重启读回、关联一致性检查、按编号折半查找、
筛选统计、按开始时间排序，以及选做扩展“多字段下标索引”。

默认 CMake 构建只构建控制台程序和 C 测试，不依赖任何图形库。图形界面
`nogo_gui` 是独立的 Win32 目标，只有显式开启 `-DNOGO_BUILD_GUI=ON` 时
才构建，运行时复用同一套 `nogo_core` 业务/存取模块。根目录同时提供已构建
的 `nogo_gui.exe`、样例数据和快捷方式。

详细规则见 [SPEC.md](SPEC.md)，后续修改约束见 [AGENTS.md](AGENTS.md)，
设计说明与 AI 协作记录见 [REPORT.md](REPORT.md)。

## 1. 目录结构

```text
.
├─ CMakeLists.txt
├─ README.md
├─ SPEC.md
├─ AGENTS.md
├─ REPORT.md
├─ players.txt / games.txt     根目录启动数据（GUI 和控制台默认读取）
├─ nogo_gui.exe                已构建的 Win32 图形界面
├─ nogo.exe                    已构建的控制台程序
├─ 不围棋管理系统.lnk           根目录快捷方式，指向 nogo_gui.exe
├─ 启动图形界面.cmd             快捷方式失效时的可移植启动入口
├─ docs/
│  ├─ gui_players.png          GUI 棋手页截图
│  └─ gui_games.png            GUI 棋局页截图
├─ NoGo_course_design.zip      完整项目打包
├─ src/
│  ├─ model.h / model.c       记录类型、常量、字段与时间格式校验
│  ├─ index.h / index.c       多字段下标索引（懒重建 + 折半查找）
│  ├─ manager.h / manager.c   增删改查、统计、引用规则、一致性检查
│  ├─ storage.h / storage.c   文本解析、加载报告、保存
│  ├─ ui.h / ui.c             空表提示、中文列对齐、详情输出
│  ├─ gui_win32.c             可选的 Win32 图形界面（默认构建不编译）
│  └─ main.c                  控制台菜单、输入与调用
└─ tests/
   ├─ players.txt              可正常读入的样例棋手（4 条）
   ├─ games.txt                可正常读入的样例棋局（3 条）
   ├─ test_support.h / .c      测试上下文与断言
   ├─ test_suites.h
   ├─ test_main.c              测试入口
   ├─ test_model.c
   ├─ test_manager.c
   ├─ test_storage.c
   ├─ test_index.c
   ├─ test_ui.c
   ├─ console_roundtrip.ps1    真实菜单往返测试
   ├─ gui_smoke.ps1            GUI 启动、只读加载、退出测试
   ├─ gui_add_smoke.ps1        GUI 表单新增并自动保存测试
   └─ README.md                测试说明
```

## 2. 验证过的编译器与构建环境

2026-12-17 在本机实际验证通过：

- Windows + Windows PowerShell 5.1
- CMake 4.4.2
- GCC 16.2.0（MinGW-w64，`x86_64-ucrt-posix-seh` 工具链，GNU Make 生成器）
- 生成器：`MinGW Makefiles`
- 测试结果：`nogo_tests.exe` 共 **754 项检查、0 项失败**；
  默认构建 `ctest` **2/2 通过**（C 测试 + 控制台往返脚本）；开启 GUI 后
  `ctest` **4/4 通过**（另加两个 GUI smoke 测试）；默认和 GUI 构建都连续
  重复运行 5 轮，全部通过。

控制台/测试构建经过 Debug、Release 两轮验证；GUI 开启后的 Release 构建和
4 项 CTest 也已在 2026-12-17 验证。所有验证均在**纯 ASCII 源码路径**下执行。

> **本机路径注意事项（已验证）**
>
> 1. 当源码路径包含中文（例如本机的 `...\DSH_works\课设`）时，
>    `MinGW Makefiles` 生成的 makefile 在构建阶段会报找不到 `src/model.c`；
>    CMake/Ninja 组合在本机则会在检测编译器 ABI 后挂起（最小空工程也复现）。
>    因此本机构建前请先把项目复制到纯 ASCII 路径，例如
>    `C:\nogo_project\`，再执行下面的命令。
> 2. 请显式使用 `-G "MinGW Makefiles"`，不要使用默认的 Ninja。
> 3. 本机未安装可用的 Visual Studio；`Visual Studio 17 2022` 生成器不可用。

在纯 ASCII 路径的项目根目录执行：

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

成功后生成：

- `build\nogo.exe`（控制台程序）
- `build\nogo_tests.exe`（C 测试程序）

需要图形界面时，使用独立的构建目录并显式开启选项：

```powershell
cmake -S . -B build-gui -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DNOGO_BUILD_GUI=ON
cmake --build build-gui --parallel 4
ctest --test-dir build-gui --output-on-failure
```

此时还会生成 `build-gui\nogo_gui.exe`。默认构建（不传 `NOGO_BUILD_GUI` 或
传 `OFF`）不会编译 `gui_win32.c`，也不会链接 `comctl32`、`gdi32`、`user32`。

默认构建在配置阶段不要求显式指定 `windres`；如个别 MinGW 安装找不到资源
编译器，可追加 `-DCMAKE_RC_COMPILER=C:/mingw64/bin/windres.exe`（本机曾用
该参数完成一次验证；下方最终给出的 Release 验证命令不使用它）。

## 3. 运行控制台程序

程序启动时从当前工作目录读取 `players.txt` 和 `games.txt`；也可以传入
两个路径显式指定文件：

```powershell
.\build\nogo.exe
.\build\nogo.exe 路径\players.txt 路径\games.txt
```

传入两个路径时第一个是棋手表文件，第二个是棋局表文件。示例（把样例复制
到独立的 `data` 目录，避免修改测试样例）：

```powershell
New-Item -ItemType Directory -Force data | Out-Null
Copy-Item tests\players.txt data\players.txt -Force
Copy-Item tests\games.txt data\games.txt -Force
.\build\nogo.exe .\data\players.txt .\data\games.txt
```

在真实控制台窗口运行时，程序会自动把 Windows 控制台输入、输出代码页设置
为 UTF-8；输入输出被重定向时不会改动共享控制台代码页，以免影响管道。
如果旧终端仍然显示乱码，可先执行 `chcp 65001`。菜单中：

- `1` 显示全部棋手，`2` 显示全部棋局；
- `3`/`4` 按编号精确查找（所有按编号查找与定位均使用折半查找）；
- `5`-`10` 新增、修改、删除，成功后**立即写回文件**并提示保存结果；
- `11`/`12` 按身份/姓名精确查询，`13` 查询棋手参赛统计；
- `14` 按开始时间排序输出（只影响输出副本，不改变主表按编号的顺序）；
- `15` 手动保存；
- `16` 检查棋手与棋局关联一致性；
- `17` 重新从文件加载；
- `0` 退出。

新增/修改/删除保存失败时程序会报告失败；删除仍被棋局引用的棋手会被拒绝，
并列出所有相关棋局编号，不修改内存和磁盘记录。

## 4. 图形界面与快捷方式

图形界面由 `src/gui_win32.c` 实现，只使用 Win32 API 和通用控件，不引入
第三方图形库；界面层不重复业务逻辑，查询、校验、增删改和保存都调用
`nogo_core` 中的 `manager` / `storage`。它仅支持 Windows。

### 4.1 启动

- 推荐双击项目根目录的 **`不围棋管理系统.lnk`**。快捷方式的目标是
  `nogo_gui.exe`，起始位置是项目根目录。
- 也可以直接双击 `nogo_gui.exe`；如果复制/移动项目后 `.lnk` 的绝对路径
  失效，双击 `启动图形界面.cmd`（它先切换到自身所在目录再启动 GUI）。
- 如果 Windows 第一次打开快捷方式或 `nogo_gui.exe` 时弹出“打开文件 -
  安全警告”，选择“打开”即可继续。这是 Windows 对可执行文件来源/完整性
  的提示，不会改变程序行为；提交压缩包解压到普通目录后通常不会再出现。
- GUI 启动时从当前工作目录依次读取 `players.txt`、`games.txt`。根目录
  已复制样例数据，因此上述入口都可以直接打开示例。
- 非 Windows 平台只需使用控制台程序和 C 测试；默认构建不依赖 GUI。

### 4.2 界面与操作

界面使用系统默认的灰白配色和标准控件，结构尽量简单：

- 顶部单选按钮切换“棋手管理 / 棋局管理”；列表始终按各自编号升序。
- 筛选项按精确值匹配：棋手可按编号、姓名、身份查找；棋局可按编号查找，
  并可勾选“按开始时间显示”（只改变列表显示顺序，不改变主表编号顺序）。
- 列表下方是当前记录的表单：`新建`、`修改选中`、`保存`、`删除选中`；
  棋手页还有`参赛统计`。删除须确认；保存/删除后立即写回文件并提示。
- 菜单“文件”提供`重新加载`、`手动保存`、`一致性检查`、`退出`；
  “帮助”提供`关于`。
- 修改记录时编号不可编辑；时间、战况、引用关系和棋手删除规则仍由
  `manager` 统一校验。删除仍被棋局引用的棋手会被拒绝并列出相关棋局编号。

![图形界面：棋手页](docs/gui_players.png)

![图形界面：棋局页](docs/gui_games.png)

## 5. 运行测试

推荐通过 CTest 运行全部测试：

```powershell
ctest --test-dir build --output-on-failure
```

默认构建在找到 PowerShell 时注册两个测试；开启 `NOGO_BUILD_GUI` 后还会
注册两个 GUI smoke 测试，共四项：

- `nogo_unit_tests`：直接运行 `nogo_tests.exe`，覆盖模型校验、业务规则、
  文件存取、索引和 UI；
- `nogo_console_roundtrip`：用 `tests/console_roundtrip.ps1` 驱动真实菜单，
  验证新增/修改/删除自动保存、手动保存、拒绝删除和重启读回。
- `nogo_gui_smoke`：启动 GUI、只读加载样例、确认文件未变并正常退出；
- `nogo_gui_add_smoke`：通过 GUI 表单新增 P005，确认自动写回 `players.txt`。

也可以单独运行 C 测试：

```powershell
.\build\nogo_tests.exe
```

预期结尾输出：

```text
== 不围棋课程设计自动化测试：共 754 项检查，0 项失败 ==
```

测试详情见 [tests/README.md](tests/README.md)。

样例数据固定在 `tests/players.txt` 和 `tests/games.txt`：

```text
P001 职业 柯洁 九段 棋圣
P002 职业 连笑 九段 天元
P003 职业 战鹰 二段 无
P004 业余 小陈 未定段 无
```

```text
G001 P001 P002 2026/11/28/15 # 0
G002 P002 P003 2026/11/29/10 2026/11/29/12 1
G003 P001 P004 2026/11/29/15 2026/11/29/17 2
```

样例本身是可正常加载的合法数据；自动化测试会在临时目录 / 临时文件中构造
非法行、重复编号等异常数据，不会修改这两份样例。

## 6. 功能与实现要点

- 数据采用 `Database.players[999]` 与 `Database.games[999]` 结构体数组，
  不使用链表，也不使用全局变量或全局数组。
- 读取顺序固定为“先棋手、后棋局”；非法记录逐条输出
  `文件名:行号: 原因` 后跳过继续；重复编号保留先读入的有效记录；加载只更新
  内存，不写文件。
- 编号格式为 `P001`-`P999` / `G001`-`G999`，新增、删除后用数组移动保持
  主表按编号升序。
- 棋手编号和棋局编号在业务接口层禁止修改，不只是菜单层隐藏。
- 时间格式 `YYYY/MM/DD/HH` 会校验真实日期（含闰年）与 00-23 时；
  战况 0 必须配 `#`，战况 1/2 必须配合法且不早于开始时间的结束时间，
  结束时间等于开始时间合法。
- 选做扩展：`src/index.c` 为开始时间、棋手A编号、棋手B编号及复合键
  （棋手A编号，战况）建立下标索引；初始 dirty，记录变化置 dirty，首次查询
  才重建并排序，查询使用折半查找。C 测试将索引结果与线性扫描逐项比较。
- `ui.c` 按 UTF-8 显示宽度补齐列，中文全角字符按 2 列处理；所有打印函数
  接受 `FILE *`，空表提示可被测试直接验证。
- 图形界面 `gui_win32.c` 只负责 Win32 控件、显示和事件分发；数据库、索引、
  校验和文件读写全部复用 `nogo_core`。GUI 测试默认不注册在“不开启 GUI”的
  构建中。
