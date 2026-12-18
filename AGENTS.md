# AGENTS.md

本文件约束后续对“不围棋（NoGo）棋手与棋局管理系统”的修改。
最高依据是 `SPEC.md` 和用户题目要求；不得为了“方便实现”擅自改变规则。

## 1. 语言与构建

- 使用标准 C11（`-std=c11` 语义，CMake 中关闭扩展），源文件用 `.c`，
  头文件用 `.h`；除可选的界面层外只使用 C 标准库。
- 默认 CMake 构建只生成控制台程序 `nogo` 和 C 测试 `nogo_tests`；
  `NOGO_BUILD_GUI` 默认 `OFF`，默认构建不编译 GUI、不链接图形库。
  可选的 Win32 图形界面是独立目标 `nogo_gui`，只有
  `-DNOGO_BUILD_GUI=ON` 时才构建，不能污染默认控制台构建。
- 核心模块（`model`、`index`、`manager`、`storage`）不得依赖 Windows
  专用 API。`ui.c` 的 UTF-8 控制台适配和 `gui_win32.c` 属于可选的界面
  适配层；`gui_win32.c` 只负责 Win32 控件和事件，不得复制业务规则。
- 每个目标都必须启用编译警告；提交前处理全部警告，不用 `#pragma`
  或强制关闭警告来掩盖问题。
- 本机已验证的构建方式（详见 `README.md`）：GCC 16.2.0 / MinGW-w64、
  CMake 4.4.2、`MinGW Makefiles`，并在纯 ASCII 源码路径下构建和运行
  CTest。修改 `CMakeLists.txt` 后必须重新验证配置、构建和全部测试。

## 2. 数据组织

- 记录用固定容量结构体数组保存：`Database.players[]`、`Database.games[]`。
  禁止使用链表。
- 禁止全局变量和全局数组；数据库、记录、结果缓冲区都通过函数参数传递，
  需要可变状态时传 `Database *`。函数内部的局部数组可以按需使用，但不得
  用 `static` 变成跨调用全局状态。
- 两个主表始终按各自编号升序。新增和删除后必须保持有序；按编号查找必须
  使用折半查找，不得为了省事改成线性扫描。
- 编号上限和数组容量均为 999；不得偷偷扩大数组或用动态扩容替代作边界
  测试。第 999 条可加入，第 1000 条必须被拒绝并返回 `MANAGER_ERR_FULL`。
- 棋局对棋手的引用必须有效；删除棋手时若仍有引用，必须拒绝并列出所有
  相关棋局编号，不得级联删除棋局，也不得留下悬空引用。

## 3. 可读性与具名常量

- 函数职责单一，尽量控制在 60 行以内；超出时先考虑拆分辅助函数，不要
  用压缩空行、缩写变量等方式规避。
- 离散状态使用 `enum` 或 `#define` 具名常量，不在业务代码中写魔法数字。
  现有常量集中在 `src/model.h`，状态码在 `manager.h`、`storage.h`。
- 名称表达意图，错误原因用中文可读文本；核心业务函数返回明确状态码，
  不返回模糊的布尔值代替多种失败原因。
- 注释解释“为什么”和边界条件，不堆砌无信息量的逐行复述。新增或修改
  规则时同步更新 `SPEC.md` 和测试预期。
- 文件格式、字段容量、时间格式等常量要从公共头文件引用，不在多个文件
  里各写一份字面量。

## 4. 文件分工与测试

- `src/main.c`：菜单、用户输入、调用业务接口、显示结果；不得重复业务
  校验、不得自己实现增删改规则。
- `src/manager.c` / `manager.h`：查找、增删改、查询、统计、关联检查。
- `src/storage.c` / `storage.h`：文件和文本解析、保存、错误报告。
- `src/model.c` / `model.h`：记录类型、常量、字段与时间规则校验。
- `src/ui.c` / `ui.h`：对齐输出、空表提示、详情显示；打印函数接受
  `FILE *`，测试可直接调用。
- `src/gui_win32.c`：可选的 Win32 图形界面；只做控件布局、事件分发、
  文本转换、确认框和报告窗口，查询/校验/保存全部调用 manager/storage。
- `tests/` 下的 C 测试直接包含并调用 manager/storage/model/index/ui 的
  公共接口，不只通过控制台菜单测试；测试可创建并清理临时文件。
  控制台往返脚本测试真实菜单和文件写回；开启 GUI 后还会运行
  `gui_smoke.ps1` 和 `gui_add_smoke.ps1`，分别验证只读启动和表单新增保存。
- 文件加载必须走与新增相同的业务校验接口，不要复制一套不同的校验逻辑。

## 5. 规约、测试优先与完成标准

- 严格遵守 `SPEC.md`；需求有歧义时先记录到 `SPEC.md` 再实现，不擅自修改
  已有规则（尤其是删除棋手的拒绝规则、编号不可修改、时间/战况联动）。
- 每次改动后至少重新编译并运行全部 C 测试；涉及菜单/保存/加载时还要
  重新运行控制台往返测试。修复缺陷时先补或明确一个能暴露问题的测试用例。
- 至少保持以下覆盖：重复编号、非法行与字段数、非法日期/小时、A == B、
  引用不存在棋手、编号禁止修改、战况/结束时间联动、结束时间等于开始
  时间、删除被引用棋手、保存重启读回、折半查找、按开始时间排序不改变
  主表、索引 dirty 置位与懒重建、索引查询与线性扫描一致、空表提示、
  999/1000 边界、手动保存；开启 GUI 时还要保持 GUI 启动/只读和表单新增
  保存的 smoke 测试通过。
- 每次保存/加载相关改动都要检查两表一致性，并验证加载不写回文件、
  增删改后自动保存、拒绝删除不改文件。
- 交付前确认：工作区无构建残留和临时可执行文件；README 的命令已验证；
  SPEC、AGENTS、README 与代码行为一致。

## 常用验证命令

在纯 ASCII 路径下执行（Windows PowerShell）：

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

直接运行 C 测试：

```powershell
.\build\nogo_tests.exe
```

验证可选图形界面（需要 Windows 和已找到的 PowerShell）：

```powershell
cmake -S . -B build-gui -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DNOGO_BUILD_GUI=ON
cmake --build build-gui --parallel 4
ctest --test-dir build-gui --output-on-failure
```

此时应通过 4 项 CTest；不开启 GUI 时只应通过 2 项。根目录的
`不围棋管理系统.lnk` 必须指向根目录 `nogo_gui.exe`，且其工作目录为项目
根目录；复制/移动项目后若绝对路径失效，使用 `启动图形界面.cmd`。

不要使用会修改 `tests/players.txt`、`tests/games.txt` 的方式做手工测试；
先把样例复制到工作目录或使用控制台脚本创建的临时副本。
