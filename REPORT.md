# 课程设计报告：不围棋（NoGo）棋手与棋局管理系统

## 1. 项目概况

本项目使用标准 C11 和 CMake 实现控制台程序，管理 `players.txt` 与
`games.txt`，并附带可选的 Windows 原生图形界面。程序启动时先读棋手文件、
再读棋局文件；逐行报告非法记录的
文件名、行号和原因后跳过，重复编号保留先读入的有效记录，加载过程只修改
内存。新增、修改、删除成功后自动写回文件，也可手动保存；退出并重新启动后
能完整读回。

主要功能包括：

- 棋手与棋局的增加、修改、删除（删除棋手采用“被引用则拒绝”规则）；
- 两个主表按各自编号升序保存，按编号查找使用折半查找；
- 按身份、姓名查询，按棋手统计参赛/胜场/进行中场次；
- 按开始时间升序输出，且不改变主表按编号的顺序；
- 加载报告、保存结果、关联一致性检查；
- 选做扩展 1“多字段下标索引”：`by_start`、`by_player_a`、
  `by_player_b`、`by_player_a_result` 四组索引，记录变化置 dirty，
  查询前懒重建并排序，再用折半查找查询；
- 可选 Win32 图形界面：两个列表页、精确筛选、表单增改删、参赛统计、
  按开始时间显示、手动保存、重新加载和一致性检查；
- 754 项 C 自动化检查、PowerShell 控制台往返测试，以及开启 GUI 后的
  2 项 GUI smoke 测试（CTest 共 4 项）。

默认 CMake 仍只构建控制台程序和 C 测试，不依赖图形库；图形界面
`nogo_gui` 是显式开启 `-DNOGO_BUILD_GUI=ON` 才构建的独立目标，复用同一套
`nogo_core` 业务和存取模块。根目录另提供已构建的 `nogo_gui.exe`、样例数据
和指向它的快捷方式。控制台界面层 `ui.c` 负责 UTF-8 显示宽度、列对齐和
打印格式。

详细规则见 `SPEC.md`，接口表见 `SPEC.md` 第 4 节，修改约束见 `AGENTS.md`。

## 2. 我作出的关键设计决定

### 2.1 主表有序数组 + 独立索引数组

我坚持主表使用 `Player players[999]`、`Game games[999]` 的结构体数组，
不使用链表；新增时先用折半查找确定位置，再用 `memmove` 移动元素。索引
不复制记录，只保存主表下标，且使用独立的 `int idx[999]` 数组。这样：

- 主表天然按编号升序，编号查找满足题目要求；
- 按开始时间、A、B 查询通过索引完成，不需要修改主表次序；
- 999 条上限在内存布局中明确可见，便于边界测试。

索引采用脏标记 + 懒重建：`game_index_init` 初始置 dirty；每次棋局新增、
修改、删除后置 dirty；查询前 `game_index_ensure` 按需重建四个索引并排序，
再使用 lower_bound/upper_bound 折半查找。我要求测试中每次操作后都把索引
查询结果与线性扫描逐项比较，而不是只检查某一个固定结果。

### 2.2 加载复用业务校验，而不是另写一套解析规则

文件加载的每一行在 `storage.c` 中完成字段切分和文本到结构体的解析后，
统一调用 `manager_add_player` / `manager_add_game`。这样“文件加载”和
“菜单新增”对编号、日期、战况联动、A!=B、引用存在性和重复编号使用同一套
校验；`storage.c` 不复制业务规则。加载器在内存中调用这些新增接口，但
加载流程本身不调用保存函数，因此读取不会写回磁盘。

### 2.3 删除被引用棋手时拒绝，不级联删除

题目已经明确删除被引用棋手时采用拒绝规则。我进一步确定：删除前扫描全部
棋局，收集该棋手作为 A 或 B 参与的所有棋局编号；只要存在引用就拒绝，
列出全部编号，并且不修改内存、不触发保存，两个文件的内容保持不变。
理由是保持引用完整性、避免在“只确认删除棋手”时悄悄删掉棋局，而且拒绝后
的“两表一致”可以用一致性检查和文件哈希直接验证。只有先删除相关棋局或
改掉棋局的 A/B 引用后才能删除该棋手。

### 2.4 编号不可修改放在业务层

棋手编号和棋局编号不仅在菜单中不提供修改选项，`manager_update_player`
和 `manager_update_game` 还比较传入记录的 `id` 与原编号；不同则返回
`MANAGER_ERR_ID_IMMUTABLE`。这样直接调用业务接口的测试也无法绕过规则。
修改棋局的战况或结束时间时，业务层按整条棋局重新校验时间/战况联动，不接受
只检查单个字段的提交。

### 2.5 图形界面作为可选适配层，而不是第二套业务实现

图形界面需求是后加的。为了不破坏已经验证的控制台默认构建和 754 项检查，
我把 `gui_win32.c` 做成独立的 Win32 目标，默认 `NOGO_BUILD_GUI=OFF`；开启后
才链接系统 GUI 库。界面采用系统默认灰白配色、标准按钮、列表和单选按钮
切页，不做自绘主题，满足“简单单调”的要求。列表筛选、新增、修改、删除、
统计、保存和重新加载全部调用 `manager` / `storage`，界面只负责控件布局、
事件分发和 UTF-8/宽字符转换；因此删除被引用棋手、编号不可修改、时间/战况
联动等规则不会出现两种行为。快捷方式的工作目录固定为项目根目录，使
GUI 按约定从当前目录读取两份数据文件。

## 3. AI 协作关键环节

以下 5 个环节分别覆盖设计决定、AI 生成代码的缺陷或遗漏、暴露问题的用例，
以及定位和验证过程。

### 环节 1：把“索引懒重建”从需求变成可验收约束

- **设计决定**：主表保持按编号升序，开始时间/A/B/复合键用独立索引数组，
  dirty 标记后查询前统一 ensure，不要求每次新增都维护四组索引。
- **AI 参与**：AI 生成 `src/index.c` 和 `src/index.h`，包括
  `game_index_init`、`game_index_mark_dirty`、`game_index_ensure` 及四个
  折半区间查询接口。
- **核查与验证**：我检查了“初始 dirty=1、变更后 dirty=1、首次查询后
  dirty=0、`count != game_count` 时也重建”等路径，并要求
  `test_dirty_lazy_rebuild`、`test_index_queries_match_linear_scan` 和
  `test_start_order_keeps_main_table` 覆盖。索引对照测试在每次新增、修改、
  删除后，将开始时间、A、B、复合键的索引结果与线性扫描结果逐项比较，
  确认一致；同时检查主表编号顺序未被索引排序改变。
- **结果**：这一环节没有依赖 AI 的自我描述，而是以“索引结果 == 线性扫描
  结果”和主表不变作为验收标准，避免索引漏维护时测试仍通过。

### 环节 2：加载与删除规则必须由状态和文件内容共同证明

- **设计决定**：非法行要带文件名、行号、原因；重复编号保留先读入记录；
  加载不写文件；删除被引用棋手要拒绝并列出所有相关棋局编号，且不触发保存。
- **AI 参与**：AI 生成 `storage_load`、`manager_delete_player`、引用列表
  结构和菜单输出。
- **核查与验证**：仅检查返回值不足以证明“拒绝删除没有顺手写文件”或
  “加载没有写回”。我用 `test_load_reports_invalid_and_skips` 检查每行报告
  与后续合法行仍能读入，用 `test_load_does_not_modify_files` 比较加载前后
  文件字节，用 `test_delete_referenced_player` 检查引用编号列表、两表不变和
  删除未引用棋手后的一致性，再用 `console_roundtrip.ps1` 检查真实菜单删除
  被引用棋手时两个文件哈希不变。
- **结果**：控制台脚本还验证了“删除未引用棋手后再重启读回”和只读重启
  不修改文件。相关用例全部通过。

### 环节 3：AI 生成的 UI 测试对中文列宽预期错误

- **现象**：第一次运行 `nogo_tests.exe` 时，754 项检查中有 2 项失败，
  都位于 `test_ui.c` 的 `test_tables_and_details`：表头行和 P001 行的
  “段位”列空格数量与测试预期不一致。
- **定位**：打印实际输出并检查数据，发现样例中有“未定段”这个 3 个汉字
  的段位，显示宽度为 6；而“段位”表头和“九段”的显示宽度为 4。实现采用
  “整列取最大显示宽度”的一致对齐规则，所以段位列应补到 6 列。AI 初版
  测试按较窄列宽写了预期字符串，是测试预期错误，不是运行结果错位。
- **修复与复验**：修正 `tests/test_ui.c` 中表头和 P001 行的期望空格，保留
  动态列宽实现；重新运行全部检查后为 **754 项、0 失败**。这个用例提醒我：
  列对齐的预期必须由数据中的最大显示宽度推导，不能凭表头宽度手写。

### 环节 4：AI 初始构建说明遗漏了本机生成器和中文路径限制

- **设计决定/约束**：交付的 README 必须给出“本机验证过”的编译器、
  生成器和命令，不能只写通用的 `cmake -S . -B build`。
- **AI 遗漏**：初次使用 CMake 默认 Ninja 时，配置在检测到 GCC 16.2.0 的
  ABI 信息后长时间停住；在含中文的源码路径下使用 MinGW Makefiles 时，
  构建阶段又报找不到 `src/model.c` 目标。AI 最初的构建命令没有考虑这两个
  环境限制。
- **定位过程**：检查到 `cmake.exe`/`ninja.exe` 停在配置阶段且没有编译进程；
  用只有一个空 `main.c` 的最小 CMake 工程重复 Ninja，仍然挂起，因此确认是
  本机 CMake 4.4.2 + Ninja 1.13.2 环境问题，而非业务源码错误。随后把项目
  复制到纯 ASCII 的临时路径，改用
  `-G "MinGW Makefiles"`，配置和构建均成功。
- **修复与验证**：README 明确记录“复制到纯 ASCII 路径 + MinGW Makefiles”，
  并说明 Ninja 挂起现象；测试说明同步更新。最终在
  `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_verify_20261217_141443`
  重新执行 Release 配置、构建、CTest，两个测试均通过。
- **追加 GUI 后的同类问题**：AI 生成的 GUI 源码使用了不存在的 ListView
  样式 `LVS_NOHSCROLL`，MinGW 构建立即报错；去掉该样式并改用
  `ShowScrollBar` 隐藏横向滚动条后编译通过。GUI 自动化脚本初版用
  `FindWindow` 查找窗口、用 `Start-Process -PassThru` 获取退出码，分别在
  PowerShell 中找不到窗口和得到空退出码；改成按进程 ID 枚举顶层窗口、
  使用 `Process.Start` + `ProcessStartInfo` 后，两个 GUI smoke 测试通过。
  最终在 `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_gui_verify`
  重新配置、构建，CTest 4/4 通过。
- **最终复验暴露的控制台缺陷**：修复 GUI 后做重复验证时，
  `nogo_console_roundtrip` 出现“同一环境第一次通过、后续运行失败”。失败
  时程序把整段输入当作 7 个非法菜单项，`games.txt` 没有新增 G004；用手工
  管道对同一个 exe 输入则正常。定位到 `src/ui.c` 的
  `ui_enable_utf8_console` 在 stdin/stdout 被重定向时仍无条件修改控制台
  代码页，污染了共享控制台状态，导致后续 Windows PowerShell 5.1 子进程
  的管道输入异常。修复方式是用 `GetConsoleMode` 确认句柄是真实控制台后
  才设置代码页；之后先连续 8 次单跑控制台测试全部通过，再在
  `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_final_verify_20261217`
  中让默认 CTest 2/2 和 GUI CTest 4/4 各连续 5 轮全部通过。这个用例说明
  “跑一次通过”不足以证明控制台/管道交互可靠，重复运行和比较输入后的
  真实菜单回显是必要的。

### 环节 5：AI 生成的菜单修改函数超过 60 行，经审查后拆分

- **AI 缺陷**：功能测试全部通过后，我对 C 源码做函数长度检查，发现
  `src/main.c` 的 `menu_update_player` 约 70 行，超过“单函数尽量不超过
  60 行”的约束；`src/storage.c` 的 `load_players` / `load_games` 约 64 行。
- **暴露方式**：没有测试用例因函数长度失败；这是代码审查发现的风格和
  可读性问题，不是业务缺陷。
- **修复**：把棋手修改字段的输入和临时变量抽取为
  `ask_player_field(Player *updated)`，`menu_update_player` 只负责查找、
  确认、调用业务和保存。拆分后两个函数各约 34 行，调用顺序、提示文本和
  取消语义保持不变；加载函数保留接近 60 行的结构，因为逐字段错误报告需要
  必要的上下文。
- **复验**：拆分后在新的纯 ASCII 临时副本重新执行 CMake Release 构建和
  全部测试，仍为 754 项检查、0 失败，CTest 2/2 通过。这个环节说明
  “测试全绿”不等于可读性达标，需要额外做静态检查和人工阅读。

## 4. 测试记录

### 4.1 环境

- 日期：2026-12-17
- 系统/终端：Windows，Windows PowerShell 5.1
- 编译器：GCC 16.2.0（MinGW-w64）
- 构建工具：CMake 4.4.2，生成器 `MinGW Makefiles`
- 源码验证路径：纯 ASCII 临时副本
  `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_verify_20261217_141443`
  （工作区原路径含中文；验证命令与 README 一致）
- 最终验证路径：纯 ASCII 临时副本
  `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_final_verify_20261217`
- 早期 GUI 验证路径：纯 ASCII 临时副本
  `C:\Users\md071\AppData\Local\Temp\dsh-XzTD7Y\nogo_gui_verify`

### 4.2 最终构建和测试命令

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
.\build\nogo_tests.exe
```

开启图形界面时使用独立构建目录：

```powershell
cmake -S . -B build-gui -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DNOGO_BUILD_GUI=ON
cmake --build build-gui --parallel 4
ctest --test-dir build-gui --output-on-failure
```

### 4.3 结果记录

| 步骤 | 结果 | 记录 |
| --- | --- | --- |
| CMake 配置 | 通过 | GCC 16.2.0，`MinGW Makefiles`，配置约 0.9 秒，生成约 0.3 秒 |
| CMake 构建 | 通过，无编译警告 | 默认生成 `nogo.exe`、`nogo_tests.exe`；开启 GUI 额外生成 `nogo_gui.exe` |
| 默认构建 CTest | 通过 | 2/2；连续 5 轮全部通过，单次约 0.57~0.71 秒 |
| `nogo_unit_tests` | 通过 | CTest 用例 1/2 或 1/4，约 0.02~0.05 秒；默认和 GUI 各 5 轮 |
| `nogo_console_roundtrip` | 通过 | CTest 用例 2/2 或 2/4，约 0.53~0.68 秒；修复后另有 8 次单跑全部通过 |
| `nogo_gui_smoke` | 通过 | CTest 用例 3/4，约 1.20~1.40 秒；启动、只读、哈希不变、正常退出 |
| `nogo_gui_add_smoke` | 通过 | CTest 用例 4/4，约 1.00~1.08 秒；通过控件新增 P005 并自动保存；GUI 全量 CTest 连续 5 轮通过，单次约 2.88~3.17 秒 |
| 直接运行 `nogo_tests.exe` | 通过 | 输出“共 754 项检查，0 项失败”，退出码 0 |

在最终函数拆分之前，同一套测试也通过了 Debug 构建（含
`-Wall -Wextra -Wpedantic -Wconversion -Wshadow` 的手工 GCC 编译验证）；
最终提交前又以 Release 构建对拆分后的源码完整复验。最终复验在修复控制台
代码页副作用之后，还让默认 CTest 2/2 和 GUI CTest 4/4 各连续运行 5 轮，
并额外单跑控制台往返测试 8 次，全部通过；C 检查总数均为 754，失败数均为 0。

### 4.4 关键覆盖与自动化落点

完整的关键测试用例、输入/操作、预期结果和测试函数对应关系见 `SPEC.md`
第 5 节表 T01-T38。测试记录中的落点如下：

| 类别 | 覆盖点 | 测试落点 |
| --- | --- | --- |
| 加载 | 字段数不足/过多、非法编号、非法身份、姓名含空白、重复编号、A==B、引用不存在棋手、非法日期/小时、战况非 0/1/2、战况/结束时间不匹配 | `test_load_reports_invalid_and_skips` |
| 加载 | 只读加载前后文件不变 | `test_load_does_not_modify_files` |
| 增删改 | 按编号折半查找、重复编号拒绝、编号禁止修改、A/B 引用校验 | `test_player_insert_lookup_duplicate`、`test_game_insert_lookup_duplicate`、`test_player_update_immutable_and_delete`、`test_game_update_and_delete` |
| 删除与一致性 | 删除被引用棋手拒绝并列出 G001/G002；先删棋局再删棋手；人为悬空引用被一致性检查发现 | `test_delete_referenced_player`、`test_consistency_detects_bad_reference` |
| 边界 | 第 999 条可加入，第 1000 条返回 FULL | `test_player_capacity`、`test_game_capacity` |
| 查询统计 | 身份/姓名精确匹配、参赛/胜场/进行中统计 | `test_queries_and_reports` |
| 排序 | 按开始时间升序，主表编号顺序不变 | `test_start_order_keeps_main_table` |
| 存取 | 保存后新建数据库重新加载完整读回；错误路径返回明确状态码 | `test_save_reload_roundtrip`、`test_storage_error_statuses` |
| 索引 | dirty 初始值、变更置位、首次查询重建、索引与线性扫描一致、满 999 条 | `test_dirty_lazy_rebuild`、`test_index_queries_match_linear_scan`、`test_full_index_capacity` |
| 显示 | 中文按 2 列、动态列宽、空表提示、详情/统计输出 | `test_width_and_padding`、`test_empty_messages`、`test_tables_and_details` |
| 控制台真实流程 | 新增自动保存、修改自动保存、删除自动保存、手动保存、拒绝删除不改文件、重启读回 | `console_roundtrip.ps1` |
| 图形界面 | GUI 启动、只读加载不改文件、正常退出；通过表单新增 P005 并自动保存 | `gui_smoke.ps1`、`gui_add_smoke.ps1` |

### 4.5 保存与重启读回的专门验证

1. C 测试 `test_save_reload_roundtrip`：在内存中完成修改后保存到临时
   文件，创建新的 `Database` 并调用 `storage_load`，比较两份文件的记录数、
   字段值、编号顺序、时间与战况；通过。
2. 控制台往返脚本：第一次进程新增 G004、修改 G001 战况和结束时间、删除
   G003，每次都断言文件内容已即时改变；第二个进程重启后浏览，确认 G001、
   G002、G004 仍在、G003 已消失，并确认只读操作未改变文件哈希；通过。
3. 同一个脚本的“删除引用棋手 P001”部分比较两个文件 SHA-256，拒绝前后
   哈希相同；通过。

### 4.6 图形界面验证

1. 默认构建不注册 GUI 测试，验证控制台程序和 C 测试不受影响。
2. 开启 `-DNOGO_BUILD_GUI=ON` 后用 `MinGW Makefiles` 构建，四个目标
   （控制台、测试、核心库、GUI）均成功且无编译警告。
3. `nogo_gui_smoke` 用进程 ID 枚举窗口，确认 `NoGoMainWindow` 和
   `NoGoPageWindow` 已创建、样例数据只读加载且文件哈希不变，最后发送
   `WM_CLOSE` 检查退出码为 0。
4. `nogo_gui_add_smoke` 通过真实控件填写 P005，点击保存后确认
   `players.txt` 中出现该记录；若出现意外对话框则测试失败。
5. 截图检查确认中文显示、列表列宽、表单和按钮没有重叠，两个数据页在
   默认窗口大小下均可操作。
6. 最终在最新纯 ASCII 副本中，修复控制台代码页副作用后让默认（2/2）和
   开启 GUI（4/4）的 CTest 各连续运行 5 轮，全部通过。

## 5. 限制与说明

- 图形界面是可选层且仅支持 Windows；默认构建仍然不依赖 GUI。界面只做
  控件、显示和事件分发，不参与业务规则判断；控制台程序仍是跨平台可用的
  核心入口。
- 本机含中文路径和 Ninja 的问题来自构建环境；项目通过更换生成器并在
  纯 ASCII 路径验证解决，没有修改业务代码以绕过构建问题。
- AI 生成的代码通过了功能测试和静态检查，但“测试通过”不能证明所有
  边界都已被覆盖；因此 `SPEC.md` 仍保留明确的边界清单，后续修改必须按
  `AGENTS.md` 重新运行测试。
- 工作区中残留的 build 目录、临时编译可执行文件在提交前删除，不纳入
  最终交付；样例 `tests/players.txt` 和 `tests/games.txt` 保持为可加载的
  合法数据。

## 6. 结论

本设计完成了题目的必做功能与选做扩展 1，并增加了可选的 Win32 图形界面；
核心业务与文件存取分离并可由测试直接调用。加载错误报告、删除引用棋手
拒绝、保存后重启读回、折半查找、索引与线性扫描对照、999/1000 边界、
中文列对齐，以及 GUI 的启动/只读加载/表单新增保存均有自动化覆盖。最终
验证结果为：GCC 16.2.0 + CMake 4.4.2 + MinGW Makefiles 构建无警告，
754 项 C 检查全部通过；默认 CTest 2/2 和开启 GUI 的 CTest 4/4 均连续
5 轮通过。
