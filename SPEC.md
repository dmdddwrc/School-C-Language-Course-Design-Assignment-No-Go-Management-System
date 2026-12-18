# 不围棋（NoGo）棋手与棋局管理系统规格说明

## 1. 项目范围、扩展选择与验收用例

本项目是标准 C11 + CMake 的控制台程序，管理 `players.txt` 与 `games.txt`，
并附带一个可选的 Windows 原生图形界面。默认构建只构建控制台程序和 C 测试，
不依赖任何图形库；图形界面目标 `nogo_gui` 需要显式开启 `NOGO_BUILD_GUI`。

### 1.1 选做扩展：多字段下标索引

选用“选做1：多字段下标索引”。实现位于 `src/index.h`、`src/index.c`，
棋局主表仍按棋局编号升序保存。`GameIndex` 中保存四组独立的下标数组：

| 索引 | 排序键 | 用途 |
| --- | --- | --- |
| `by_start` | 开始时间升序，相同开始时间按棋局编号升序 | 按开始时间输出棋局 |
| `by_player_a` | 棋手A编号，相同编号按棋局编号 | 查询棋手作为 A 参与的棋局 |
| `by_player_b` | 棋手B编号，相同编号按棋局编号 | 查询棋手作为 B 参与的棋局 |
| `by_player_a_result` | 复合键（棋手A编号，战况），再按棋局编号 | 复合键查询与测试 |

所有索引数组的长度都是 `NOGO_GAME_MAX`，即 999，与棋局主表容量一致。
索引保存的是主表下标，不复制棋局记录。

索引采用“脏标记 + 懒重建”：

1. `game_index_init` 把 `dirty` 置为 `NOGO_INDEX_DIRTY`，`count` 清零。
2. 每次棋局新增、修改、删除后，`manager` 调用 `game_index_mark_dirty`。
3. 任一索引查询先调用 `game_index_ensure`：若 `dirty` 为脏，或索引
   `count` 与当前棋局数不一致，就按当前主表重建并排序全部索引，然后
   清除 `dirty`；若已经干净，则直接使用。
4. 查询等值区间时对相应有序索引使用折半查找（`lower_bound` /
   `upper_bound`），再把对应的主表下标写入调用方数组。

验收用例：

- 初始 `dirty=1`；第一次 `game_index_ensure` 后 `dirty=0`、`count` 正确。
- 新增、修改、删除棋局后 `dirty=1`；下一次查询时自动重建。
- 用随机/顺序的多次新增、修改、删除和查询构造数据，将每个索引查询的
  结果与线性扫描结果逐项比较，必须完全一致。
- 开始时间排序只改变输出下标顺序，不改变主表中棋局的编号顺序。
- 输出容量不足时返回 -1，索引数组不越界。

对应自动化测试：`tests/test_index.c` 的
`test_dirty_lazy_rebuild`、`test_index_queries_match_linear_scan`、
`test_start_order_keeps_main_table`、`test_full_index_capacity`。

### 1.2 附加界面：Win32 图形界面（可选，非默认）

在完成上述控制台系统和选做索引之后，另外提供 Windows 原生图形界面
`src/gui_win32.c`。它只使用 Win32 API 和系统通用控件，不引入第三方图形库，
也不是默认构建目标。验收用例：

- 不传 `-DNOGO_BUILD_GUI=ON` 时，CMake 只生成控制台程序和 C 测试，不编译
  GUI 源文件，也不链接 GUI 库；控制台测试仍全部通过。
- 开启 `NOGO_BUILD_GUI=ON` 且找到 PowerShell 时，生成 `nogo_gui.exe`，并
  注册 GUI smoke 测试；CTest 共 4 项全部通过。
- GUI 从当前工作目录按“先棋手、后棋局”的顺序加载两份文件；启动加载出现
  非法记录时在只读报告窗口中报告并继续，列表显示成功读入的记录。
- 界面提供两个列表页、按编号/姓名/身份筛选、表单新增与修改、删除确认、
  参赛统计、菜单手动保存、重新加载和一致性检查；列表和表单必须调用
  `manager` / `storage`，不得复制一套业务校验。
- 列表主表始终按编号升序；棋局“按开始时间显示”只改变显示顺序，不改变
  `Database.games[]` 或文件顺序。
- 删除仍被棋局引用的棋手时拒绝删除并列出相关棋局编号，内存和文件均不改。
- 根目录的 `不围棋管理系统.lnk` 快捷方式指向 `nogo_gui.exe`，起始位置为
  项目根目录；`启动图形界面.cmd` 是可移植的备用入口。

对应自动化测试：`tests/gui_smoke.ps1`、`tests/gui_add_smoke.ps1`，以及
CTest 用例 `nogo_gui_smoke`、`nogo_gui_add_smoke`。

## 2. 数据文件格式与记录排列

### 2.1 通用格式

- UTF-8 纯文本，每行一条记录，首行不写记录条数，一直读到 EOF。
- 字段之间用一个或多个空白字符分隔；字段内容不含空白字符。
- 空行（只含空白字符的行）跳过。
- 读取时去除行尾的 `\r`、`\n`，并兼容首个文件开头的 UTF-8 BOM。
- 文件行缓冲大小为 512 字节；过长行会被报告并跳过。
- 读入阶段只修改内存 `Database`，不写回文件。
- 保存时按主表当前顺序（编号升序）写出，不写条数；每条记录以换行结尾。
- 除“写回文件”要求外，读取操作不修改磁盘文件；测试用文件内容比较验证。

### 2.2 players.txt

每行 5 个字段：

| 字段 | 规则 |
| --- | --- |
| 棋手编号 | `P` + 三位数字，范围 P001-P999；主键，唯一 |
| 身份 | 只允许字符串“职业”或“业余” |
| 姓名 | 非空，长度小于 64 字节，不能包含空白字符 |
| 段位 | 非空，长度小于 32 字节，不能包含空白字符；如“九段”“二段”“未定段” |
| 最高头衔 | 非空，长度小于 32 字节，不能包含空白字符；如“棋圣”“天元”“无” |

### 2.3 games.txt

每行 6 个字段：

| 字段 | 规则 |
| --- | --- |
| 棋局编号 | `G` + 三位数字，范围 G001-G999；主键，唯一 |
| 棋手A编号 | 黑方先手，必须在棋手表存在，且必须是合法棋手编号 |
| 棋手B编号 | 白方后手，必须在棋手表存在，且 A != B |
| 开始时间 | `YYYY/MM/DD/HH`，24 小时制；校验真实日期与 00-23 时 |
| 结束时间 | `YYYY/MM/DD/HH` 或 `#` |
| 棋局战况 | 只能是 0、1、2：0 进行中，1 棋手A胜，2 棋手B胜；无和棋 |

联动规则：

- 战况 == 0 时，结束时间必须为 `#`。
- 战况 == 1 或 2 时，结束时间必须是合法时间，且不能早于开始时间。
- 结束时间等于开始时间合法（“不早于”，不是“严格晚于”）。
- 棋局A、B必须是已成功读入棋手的编号，A 与 B 不能相同。

日期校验按公历：闰年能被 4 整除且不能被 100 整除，或能被 400 整除；
各月天数正确，小时只允许 00-23。

### 2.4 记录排列与编号查找

- `Database.players[]` 始终按棋手编号升序保存，`Database.games[]` 始终按
  棋局编号升序保存；两个主表均由结构体数组保存，不使用链表。
- 编号是固定三位数字字符串，按字典序比较与按数值比较结果一致。
- `manager_find_player_index` 与 `manager_find_game_index` 先校验参数，
  再用折半查找（lower_bound）定位精确编号；不存在返回 -1。
- 新增时也先用折半查找确定插入位置，重复编号返回
  `MANAGER_ERR_DUPLICATE_ID`，不覆盖已有记录。
- 主表容量为 999；第 999 条可加入，达到容量后新增返回
  `MANAGER_ERR_FULL`。
- 新增、删除用数组内 `memmove` 保持有序，不改变其他记录的相对顺序。

### 2.5 文件加载规则

启动或菜单“重新加载”时按固定顺序读入：

1. `players.txt`：逐行解析并调用 `manager_add_player` 做完整业务校验；
2. `games.txt`：逐行解析并调用 `manager_add_game`，此时棋手引用、
   A != B、时间与战况联动都会被检查。

对每一行非法记录：

- 向错误报告流输出 `文件名:行号: 原因`，然后跳过并继续读取下一行。
- 字段数不等于规定数量、行过长、编号非法、身份非法、姓名含空白、
  编号重复、时间非法、战况非法、A == B、引用不存在棋手等都按非法处理。
- 重复编号保留先读入的有效记录。
- 棋局引用的任一棋手未成功读入时，该棋局按非法棋局跳过并报告。
- 加载期间不写文件；加载前后文件内容保持不变。

加载摘要通过 `LoadSummary` 返回：成功读入与跳过的棋手、棋局数量。
文件无法打开时返回对应 `StorageStatus`，另一个文件仍会尝试读取；
例如棋手文件打不开时，后续棋局因引用无法验证而会被逐条报告并跳过。

## 3. 删除被引用棋手的规则与理由

采用“拒绝删除”规则：

- 删除棋手前扫描棋局表，若该棋手作为 A 或 B 出现在任一棋局中，
  返回 `MANAGER_ERR_REFERENCED`，并在 `GameRefList` 中返回所有相关
  棋局编号（每个引用棋局只记录一次）。
- 此时不修改 `players[]`、`games[]`，菜单层也不触发保存，因此两表与
  两个文件中的全部记录保持不变。
- 只有先删除全部相关棋局，或将这些棋局的 A/B 改成其他有效棋手，
  才能删除该棋手。

理由：

1. **保持引用完整性。** 棋局必须引用存在的棋手；若直接删除被引用棋手，
   要么产生悬空引用，要么必须级联删除棋局。前者违反规格，后者会在用户
   只确认删除棋手时悄悄删除棋局，容易造成数据丢失。
2. **与题目给定规则一致。** 题目明确要求“若仍有棋局引用该棋手，拒绝删除，
   列出所有相关棋局编号，保留两张表及文件中的全部记录”。
3. **可验证。** 拒绝后主表和两个文件内容均不变；删除未被引用棋手后，
   以及重启读回后，都可调用 `manager_check_consistency` 或菜单“16”检查
   两表一致。自动化测试覆盖了拒绝删除、删除未引用棋手、删除棋局后再
   删除棋手以及保存重启读回。

## 4. 主要函数接口

### 4.1 状态码约定

`ManagerStatus`（`src/manager.h`）：

| 值 | 含义 |
| --- | --- |
| `MANAGER_OK` | 成功 |
| `MANAGER_ERR_NULL` | 必要指针参数为空 |
| `MANAGER_ERR_INVALID_FIELD` | 字段格式或取值非法 |
| `MANAGER_ERR_INVALID_REFERENCE` | 棋局引用了不存在的棋手 |
| `MANAGER_ERR_DUPLICATE_ID` | 编号重复 |
| `MANAGER_ERR_NOT_FOUND` | 按编号找不到记录 |
| `MANAGER_ERR_FULL` | 表已达到 999 条上限 |
| `MANAGER_ERR_REFERENCED` | 棋手仍被棋局引用，拒绝删除 |
| `MANAGER_ERR_ID_IMMUTABLE` | 修改时试图改变主键编号 |
| `MANAGER_ERR_INCONSISTENT` | 一致性检查失败 |
| `MANAGER_ERR_INTERNAL` | 内部错误（如索引容量异常） |

`StorageStatus`（`src/storage.h`）：

| 值 | 含义 |
| --- | --- |
| `STORAGE_OK` | 成功 |
| `STORAGE_ERR_NULL` | 必要参数为空 |
| `STORAGE_ERR_OPEN_PLAYERS` | 无法打开 `players.txt` |
| `STORAGE_ERR_OPEN_GAMES` | 无法打开 `games.txt` |
| `STORAGE_ERR_READ_PLAYERS` | 读取棋手文件出错 |
| `STORAGE_ERR_READ_GAMES` | 读取棋局文件出错 |
| `STORAGE_ERR_WRITE_PLAYERS` | 写入棋手文件失败 |
| `STORAGE_ERR_WRITE_GAMES` | 写入棋局文件失败 |

### 4.2 数据模型与校验（`src/model.h`、`src/model.c`）

| 函数 | 用途 | 参数 | 返回 |
| --- | --- | --- | --- |
| `model_player_id_valid(id)` | 校验 P001-P999 | 编号字符串 | 1 合法，0 非法 |
| `model_game_id_valid(id)` | 校验 G001-G999 | 编号字符串 | 1 合法，0 非法 |
| `model_role_from_text(text)` | 把“职业/业余”转枚举 | 文本 | `PlayerRole`，非法为 `PLAYER_ROLE_INVALID` |
| `model_result_from_text(text)` | 把 0/1/2 转枚举 | 文本 | `GameResult`，非法为 `GAME_RESULT_INVALID` |
| `model_parse_datetime(text, out)` | 解析并校验时间 | 文本、输出结构 | 1 成功，0 非法 |
| `model_validate_datetime(dt)` | 校验已解析时间 | 时间结构 | 1 合法，0 非法 |
| `model_compare_datetime(a, b)` | 比较两个时间 | 时间结构 | 负数/0/正数 |
| `model_validate_player(player, reason, reason_size)` | 校验整条棋手记录 | 记录、原因缓冲区 | 1 合法，0 非法并写原因 |
| `model_validate_game_record(game, reason, reason_size)` | 校验棋局字段、时间与战况联动（不查棋手存在性） | 记录、原因缓冲区 | 1 合法，0 非法并写原因 |

`model_validate_game_record` 不访问数据库，因此“引用棋手是否存在”由
`manager_add_game` / `manager_update_game` 再检查。模型层与业务层的
校验均通过，才能写入记录。

### 4.3 索引接口（`src/index.h`、`src/index.c`）

| 函数 | 用途 | 参数 | 返回 |
| --- | --- | --- | --- |
| `game_index_init(index)` | 初始化空索引并置 dirty | 索引指针 | 无 |
| `game_index_mark_dirty(index)` | 记录变化后置 dirty | 索引指针 | 无 |
| `game_index_is_dirty(index)` | 查询 dirty 标志 | 索引指针 | 0/1 |
| `game_index_get_count(index)` | 已建索引数量 | 索引指针 | 数量 |
| `game_index_ensure(index, games, game_count)` | 按需重建并排序全部索引 | 索引、棋局主表、数量 | 0 成功，-1 参数或容量错误 |
| `game_index_list_by_start(index, games, count, out, capacity)` | 输出开始时间顺序下标 | 索引、主表、数量、输出数组、容量 | 匹配数量，-1 失败 |
| `game_index_find_by_a(...)` | 查询 A 为指定棋手的棋局下标 | 同上及棋手编号 | 匹配数量，-1 失败 |
| `game_index_find_by_b(...)` | 查询 B 为指定棋手的棋局下标 | 同上及棋手编号 | 匹配数量，-1 失败 |
| `game_index_find_by_a_result(...)` | 查询复合键（A，战况） | 同上及编号、战况 | 匹配数量，-1 失败 |

### 4.4 业务接口（`src/manager.h`、`src/manager.c`）

| 函数 | 用途 | 参数 | 返回 |
| --- | --- | --- | --- |
| `manager_init(db)` | 清零数据库并初始化索引 | 数据库指针 | 无 |
| `manager_find_player_index(db, player_id)` | 按编号折半查找棋手 | 数据库、编号 | 下标，未找到 -1 |
| `manager_find_game_index(db, game_id)` | 按编号折半查找棋局 | 数据库、编号 | 下标，未找到 -1 |
| `manager_add_player(db, player, reason, size)` | 校验、判重、按编号插入棋手 | 数据库、记录、原因缓冲区 | `ManagerStatus` |
| `manager_update_player(db, old_id, updated, reason, size)` | 按编号修改棋手；编号不可改 | 数据库、原编号、新记录、原因缓冲区 | `ManagerStatus` |
| `manager_delete_player(db, player_id, refs, reason, size)` | 删除前检查引用；被引用则拒绝并列出棋局编号 | 数据库、编号、可选引用列表、原因缓冲区 | `ManagerStatus` |
| `manager_add_game(db, game, reason, size)` | 校验字段、引用、A!=B、时间/战况联动后插入 | 数据库、记录、原因缓冲区 | `ManagerStatus` |
| `manager_update_game(db, game_id, updated, reason, size)` | 按编号修改棋局；编号不可改；重新检查全部业务规则 | 数据库、原编号、新记录、原因缓冲区 | `ManagerStatus` |
| `manager_delete_game(db, game_id, reason, size)` | 按编号删除棋局 | 数据库、编号、原因缓冲区 | `ManagerStatus` |
| `manager_find_players_by_role(db, role, indices, capacity)` | 精确匹配棋手身份 | 数据库、身份、输出下标、容量 | 匹配数，-1 参数/容量错误 |
| `manager_find_players_by_name(db, name, indices, capacity)` | 精确匹配姓名 | 数据库、姓名、输出下标、容量 | 匹配数，-1 参数/容量错误 |
| `manager_list_games_by_start(db, indices, capacity)` | 按开始时间输出棋局下标（不改变主表） | 数据库、输出下标、容量 | 匹配数，-1 失败 |
| `manager_report_player_games(db, player_id, report)` | 统计该棋手参赛、胜场、进行中场次 | 数据库、编号、统计结果 | `ManagerStatus` |
| `manager_check_consistency(db, detail, size)` | 检查字段、编号排序唯一性及引用完整性 | 数据库、详情缓冲区 | `ManagerStatus`，不一致返回 `MANAGER_ERR_INCONSISTENT` |

`manager_report_player_games` 的统计口径：

- 总场次：该棋手作为 A 或 B 的棋局数；
- 胜场：该棋手为 A 且战况 == 1，或该棋手为 B 且战况 == 2；
- 进行中场次：参与且战况 == 0；
- 结果下标按主表下标升序返回，去除查询交集重叠的影响。

### 4.5 文件存取接口（`src/storage.h`、`src/storage.c`）

| 函数 | 用途 | 参数 | 返回 |
| --- | --- | --- | --- |
| `storage_load(db, players_path, games_path, report, summary)` | 清空数据库，先读棋手再读棋局；逐条报告非法记录并跳过；只改内存 | 数据库、两个路径、错误报告流（可为 NULL）、加载摘要（可为 NULL） | `StorageStatus`；若两个文件都处理但其中有打开/读错误，返回对应错误 |
| `storage_save(db, players_path, games_path)` | 先写棋手文件，再写棋局文件；按主表编号升序写出全部记录 | 数据库、两个路径 | `StorageStatus` |
| `storage_status_text(status)` | 状态码转可读文本 | 状态码 | 静态字符串 |

加载时对非法记录的报告格式为 `文件名:行号: 原因`，例如
`players.txt:3: 字段数量错误（应为 5 个，实际 4 个）`；打开错误的报告
格式为 `文件名: 无法打开文件（原因）`。`LoadSummary` 中
`player_loaded/player_skipped/game_loaded/game_skipped` 分别记录成功与
跳过的数量。

### 4.6 界面辅助接口（`src/ui.h`、`src/ui.c`）

`ui` 只负责终端输出，所有打印函数接受 `FILE *out`，便于测试把输出写入
临时流或文件。核心函数：

| 函数 | 用途 | 参数 | 返回 |
| --- | --- | --- | --- |
| `ui_enable_utf8_console()` | 句柄为真实控制台时把输入输出代码页设为 UTF-8，重定向时跳过；其他平台空操作 | 无 | 无 |
| `ui_display_width(text)` | 计算 UTF-8 等宽终端显示宽度，中文全角按 2 列 | 字符串 | 显示宽度 |
| `ui_print_padded(out, text, width)` | 输出文本并按显示宽度补空格 | 输出流、文本、目标宽度 | 无 |
| `ui_print_players(out, db)` | 对齐输出全部棋手；空表输出提示 | 输出流、数据库 | 无 |
| `ui_print_games(out, db)` | 对齐输出全部棋局；空表输出提示 | 输出流、数据库 | 无 |
| `ui_print_players_order(out, db, indices, count)` | 按给定下标顺序输出棋手；用于查询结果 | 输出流、数据库、下标数组、数量 | 无 |
| `ui_print_games_order(out, db, indices, count)` | 按给定下标顺序输出棋局；用于查询或排序结果 | 输出流、数据库、下标数组、数量 | 无 |
| `ui_print_player(out, player)` / `ui_print_game(out, game)` | 输出完整单条详情 | 输出流、记录 | 无 |
| `ui_print_game_refs(out, refs)` | 输出棋手被引用的棋局编号列表 | 输出流、引用列表 | 无 |
| `ui_print_player_stats(out, player_id, report)` | 输出总场次、胜场、进行中场次 | 输出流、编号、统计 | 无 |

菜单输出固定使用 `stdout`；业务判断全部调用 `manager`，菜单层不重复
实现校验规则。Windows 入口调用 `ui_enable_utf8_console`，用户也可以
在终端执行 `chcp 65001`。程序不会经重定向的管道修改共享控制台代码页。

### 4.7 图形界面（`src/gui_win32.c`，可选）

图形界面没有新增业务接口，也没有独立的业务状态：`App` 保存窗口句柄和
`Database`，`Page` 保存当前页的列表与表单控件状态，所有命令最终调用本
节之前的 `manager_*` / `storage_*` 接口。主要行为：

- 启动后设置工作目录中的 `players.txt`、`games.txt` 路径，先调用
  `storage_load`；加载摘要和非法行报告通过只读文本窗口显示。
- 列表刷新用 `manager_find_players_by_role`、`manager_find_players_by_name`、
  `manager_list_games_by_start` 等查询接口；按编号查找和业务修改分别使用
  `manager_find_*_index`、`manager_add_*`、`manager_update_*`、`manager_delete_*`。
- 保存统一调用 `storage_save`，失败时显示 `storage_status_text` 给出的原因。
- 删除棋手直接复用 `manager_delete_player` 的拒绝规则；被引用时显示返回的
  `GameRefList`，不进行任何删除或保存。
- GUI 层的唯一额外职责是 Win32 消息转换、控件布局、UTF-8/宽字符转换、
  确认对话框和只读报告窗口；这些代码不写入 C 核心库目标。

## 5. 测试用例与预期结果

自动化测试分为 C 单元/集成测试、控制台往返脚本和 GUI smoke 脚本：

- `nogo_tests`：`test_model`、`test_manager`、`test_storage`、
  `test_index`、`test_ui` 五个测试套件，直接调用业务和存取函数；
- `nogo_console_roundtrip`：PowerShell 脚本驱动真实菜单，验证自动保存、
  手动保存、拒绝删除和重启读回；
- `nogo_gui_smoke`：启动 GUI、只读加载样例、确认文件未变并退出；
- `nogo_gui_add_smoke`：通过真实控件填写表单新增 P005，确认自动保存到
  `players.txt`；默认未开启 GUI 时不注册这两项。

下表列出正常、边界、异常场景及预期结果（“落点”为对应测试函数）：

| 编号 | 类型 | 场景/输入 | 预期结果 | 落点 |
| --- | --- | --- | --- | --- |
| T01 | 正常 | 新增合法棋手 P001、P002，再插入 P015，按编号折半查找 | 插入后主表按 P001、P002、P015 升序；P015 查到，P999 返回 -1 | `test_player_insert_lookup_duplicate` |
| T02 | 正常 | 新增合法棋局 G001、G003；查询开始时间顺序、A/B、统计 | 字段和引用合法时成功；统计口径正确；主表仍按编号 | `test_game_insert_lookup_duplicate`、`test_queries_and_reports` |
| T03 | 异常 | 新增重复棋手编号 P002 / 重复棋局编号 G002 | 返回 `MANAGER_ERR_DUPLICATE_ID`，原记录保留，数量不变 | `test_player_insert_lookup_duplicate`、`test_game_insert_lookup_duplicate` |
| T04 | 异常 | 文件中有 4 个或 6 个棋手字段、5 个或 7 个棋局字段 | 加载时报告“字段数量错误”，跳过该行，后续行继续 | `test_load_reports_invalid_and_skips` |
| T05 | 异常 | 棋手编号 `P000`、`P1000`、`X001`，棋局编号 `G000` | 模型/新增/加载均拒绝，报告编号格式非法 | `test_ids_and_text_enums`、`test_player_validation`、`test_game_field_validation`、`test_load_reports_invalid_and_skips` |
| T06 | 异常 | 身份写成“职业棋手”等非“职业/业余”；字段为空；姓名含空格/制表符 | 返回 `MANAGER_ERR_INVALID_FIELD`，原因含对应字段信息；加载时跳过 | `test_player_validation`、`test_load_reports_invalid_and_skips` |
| T07 | 异常 | 开始时间 `2026/02/30/10`、月份 13、日 0、小时 24 或 -1 | 解析/校验失败，记录拒绝并报告“开始时间非法” | `test_datetime_validation`、`test_game_field_validation` |
| T08 | 边界 | 闰年 `2024/02/29` 与平年 `2026/02/29` | 前者合法，后者非法 | `test_datetime_validation` |
| T09 | 异常 | 棋局 A、B 都填 P001 | 返回 `MANAGER_ERR_INVALID_FIELD`，原因含“不能相同” | `test_game_linkage_validation`、`test_game_insert_lookup_duplicate` |
| T10 | 异常 | 新增或修改棋局的 A/B 使用不存在的 P999 | 返回 `MANAGER_ERR_INVALID_REFERENCE`，报告不存在的棋手编号 | `test_game_insert_lookup_duplicate`、`test_game_update_and_delete` |
| T11 | 异常 | 战况为 0 但结束时间不是 `#`；战况为 1/2 但结束时间为 `#` | 返回 `MANAGER_ERR_INVALID_FIELD`，原因说明结束时间与战况不匹配 | `test_game_linkage_validation`、`test_game_update_and_delete` |
| T12 | 异常 | 结束时间早于开始时间（跨日/同年不同小时） | 拒绝，原因“结束时间不能早于开始时间” | `test_game_linkage_validation` |
| T13 | 边界 | 战况为 1 或 2，结束时间与开始时间完全相同 | 合法，可写入 | `test_game_linkage_validation` |
| T14 | 异常 | 战况字段为 3、-1、`x` 或 `12` | 拒绝，原因“战况只能为 0、1 或 2”；加载时跳过该行 | `test_game_field_validation`、`test_load_reports_invalid_and_skips` |
| T15 | 异常 | 修改棋手/棋局时 `updated->id` 与原编号不同 | 返回 `MANAGER_ERR_ID_IMMUTABLE`，原因含“编号禁止修改”，记录不变；菜单不提供编号修改字段 | `test_player_update_immutable_and_delete`、`test_game_update_and_delete` |
| T16 | 正常 | 修改棋局战况和结束时间，或只改战况后提交 | 两个字段一起按 T11-T13 联动重新校验；合法才更新 | `test_game_update_and_delete` |
| T17 | 正常 | 删除未被引用的棋手 | 删除成功，剩余棋手保持编号升序，索引 dirty 置位 | `test_player_update_immutable_and_delete` |
| T18 | 边界/异常 | 删除仍被 G001、G002 引用的 P001 | 返回 `MANAGER_ERR_REFERENCED`，`refs` 列出 G001、G002；两表不变；传入 `refs=NULL` 时也拒绝 | `test_delete_referenced_player` |
| T19 | 正常 | 先删除全部引用棋局，再删除原被引用棋手 | 第二次删除成功；删除前后一致性检查均通过 | `test_delete_referenced_player` |
| T20 | 异常 | 人为把某棋局 B 改为 P999 后做一致性检查 | 返回 `MANAGER_ERR_INCONSISTENT`，原因指出不存在的棋手B | `test_consistency_detects_bad_reference` |
| T21 | 正常 | 按身份精确查询“职业/业余” | 只返回身份完全相等的记录，不匹配值为 -1 或空列表；`职业棋手` 不匹配“职业” | `test_queries_and_reports` |
| T22 | 正常 | 按姓名精确查询“柯洁” | 仅返回姓名为“柯洁”的棋手；“柯”或“柯洁 ”不能匹配 | `test_queries_and_reports` |
| T23 | 正常 | 查询棋手 P002 参赛统计 | 总场次 = 作为 A 或 B 的棋局数，胜场 = A 且结果 1 或 B 且结果 2，进行中 = 结果 0 | `test_queries_and_reports` |
| T24 | 正常 | 按开始时间升序输出 | 开始时间升序；开始时间相同按棋局编号升序；主表 `games[]` 的编号顺序不变 | `test_start_order_keeps_main_table` |
| T25 | 边界 | 空棋手表/空棋局表执行浏览、查询、排序 | 输出明确空表提示或“没有符合条件的棋手记录”，不崩溃 | `test_empty_messages`、`test_queries_and_reports` |
| T26 | 边界 | 连续新增到第 999 条合法记录，再新增第 1000 条 | 第 999 条成功且查到下标 998；第 1000 条返回 `MANAGER_ERR_FULL`，不越界 | `test_player_capacity`、`test_game_capacity` |
| T27 | 正常 | 新增、修改、删除后调用 `storage_save`，新建 `Database` 再 `storage_load` | 两份文件内容与内存一致；记录数、字段、编号顺序、时间与战况全部完整读回 | `test_save_reload_roundtrip` |
| T28 | 正常 | 加载含非法行、重复编号、引用不存在棋手的文件 | 报告每行非法原因，跳过非法记录；合法记录保留；重复编号保留首个有效记录 | `test_load_reports_invalid_and_skips` |
| T29 | 正常 | 仅加载文件，不调用保存；比较前后文件哈希/内容 | 两个数据文件字节不变，加载只更新内存 | `test_load_does_not_modify_files` |
| T30 | 异常 | 调用删除后查询不存在编号、保存到不可写路径、打开不存在的文件、传入空参数 | 明确返回 `NOT_FOUND`、`STORAGE_ERR_WRITE_*`、`STORAGE_ERR_OPEN_*` 或 `*_ERR_NULL` | `test_storage_error_statuses`、`test_player_update_immutable_and_delete` |
| T31 | 边界/正常 | `game_index_init` 后检查 dirty；首次查询后检查；新增/修改/删除后再查询 | 初始 dirty=1；首次 ensure 后 dirty=0；每次业务变更后 dirty=1；下一次查询自动重建 | `test_dirty_lazy_rebuild` |
| T32 | 正常 | 多次新增、修改、删除后，分别用索引查询 A、B、复合键、开始时间，再线性扫描同样条件 | 每组索引结果与线性扫描完全相同（逐项比较） | `test_index_queries_match_linear_scan` |
| T33 | 边界 | 用 999 条棋局填满索引，查询满容量与容量不足的情况 | 满容量返回 999 条正确下标；容量不足返回 -1，索引不越界 | `test_full_index_capacity` |
| T34 | 边界 | 中文表头、中文姓名、段位“未定段”、超宽文本 | 列宽按 UTF-8 显示宽度计算，中文按 2 列对齐，超宽不截断 | `test_width_and_padding`、`test_tables_and_details` |
| T35 | 正常 | 菜单“15. 手动保存” | 返回保存成功提示，两份文件写出当前全部排序记录 | `console_roundtrip.ps1` |
| T36 | 正常 | 通过真实菜单新增 G004、修改 G001、删除 G003，不执行手动保存 | 每次增删改后立即自动保存并提示；文件内容随之更新 | `console_roundtrip.ps1` |
| T37 | 正常 | 菜单中删除被 G001 引用的 P001 | 拒绝删除并列出 G001；两张表及两个文件哈希不变 | `console_roundtrip.ps1` |
| T38 | 正常 | 控制台操作后退出、重新启动进程、只读浏览 | 完整读回之前的修改；只读操作不改变文件；一致性检查通过 | `console_roundtrip.ps1`、`test_save_reload_roundtrip` |
| T39 | 正常 | 启动 GUI 打开合法样例，浏览后退出 | 主窗口和棋手页创建成功，加载 4+3 条记录，文件哈希不变，进程退出码 0 | `gui_smoke.ps1` |
| T40 | 正常 | 在 GUI 棋手页点击“新建”，填写 P005/职业/测试五/一段/无，再点击“保存” | `players.txt` 出现 `P005 职业 测试五 一段 无`，进程可正常关闭且无失败对话框 | `gui_add_smoke.ps1` |

补充说明：

- `test_load_reports_invalid_and_skips` 的行级测试同时验证了报告中的
  文件名、行号和原因；字段数不足/过多、非法编号、非法身份、非法日期、
  战况与结束时间不匹配、重复编号和引用缺失都在其中。
- `test_game_update_and_delete` 对修改战况/结束时间时两字段联动进行了
  提交校验，并确认 `updated` 中 `id` 改变时被拒绝。
- `console_roundtrip.ps1` 通过 PowerShell 读取实际文件字节比较哈希，
  因此能证明拒绝删除和只读加载没有“顺手写回”。
- 所有测试结束都会删除自己创建的临时文件，不污染仓库。
