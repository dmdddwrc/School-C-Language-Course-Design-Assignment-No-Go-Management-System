# 测试说明

## 样例数据

`tests/players.txt` 与 `tests/games.txt` 是可正常读入的样例数据，分别包含
4 名棋手和 3 局棋，覆盖进行中、棋手A胜、棋手B胜三种战况。

## 自动化测试

测试程序 `nogo_tests` 直接调用 `model`、`index`、`manager`、`storage` 和
`ui` 模块，不经过控制台菜单。测试会：

- 创建临时数据文件和报告文件，覆盖加载、非法行报告、保存与重启读回；
- 构造内存数据库，覆盖增删改、折半查找、关联删除拒绝、999 条边界；
- 将索引查询结果与线性扫描逐项比较，覆盖 dirty 标志与懒重建；
- 用临时输出流检查空表提示、中文列对齐和详情输出；
- 开启 GUI 时用临时数据目录启动真实窗口，验证只读加载和通过表单新增
  棋手后自动写回文件；
- 运行结束后删除自己创建的临时数据文件。

在**纯 ASCII 路径**的源码根目录执行（本机中文路径和 Ninja 的问题见根目录
README 第 2 节）：

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

单独运行 C 测试并查看检查总数：

```powershell
.\build\nogo_tests.exe
```

预期结尾为“共 754 项检查，0 项失败”。C 测试会创建并清理自己的临时文件，
不会修改 `tests/players.txt` 或 `tests/games.txt`。

## 控制台往返脚本

`console_roundtrip.ps1` 需要 PowerShell。它把样例数据复制到构建目录下的
`console_roundtrip_data`，再通过标准输入驱动真正的控制台菜单，依次验证：

1. 新增棋局 G004 后立即写回文件（不依赖手动保存）；
2. 修改 G001 的战况和结束时间后立即写回；
3. 删除 G003 后立即写回；
4. 菜单“手动保存”成功且内容不变；
5. 删除仍被 G001 引用的棋手 P001 被拒绝，文件哈希不变；
6. 新进程重启后完整读回棋手和棋局，且只读操作不修改文件。

脚本在 Windows PowerShell 5.1 或 PowerShell 7 下均可运行。CMake 找到
`pwsh` 或 `powershell` 时会自动把它注册为 CTest 用例 `nogo_console_roundtrip`。
脚本不依赖固定工作目录：它从自身所在目录读取样例，并在构建目录下创建
`console_roundtrip_data` 临时数据目录，运行结束后保留该目录不作为测试
依据（每次运行前会重新复制样例）。2026-12-17 实测默认构建的两个 CTest
（`nogo_unit_tests`、`nogo_console_roundtrip`）均通过。

## 图形界面 smoke 测试

只有开启 `-DNOGO_BUILD_GUI=ON` 并找到 PowerShell 时，CMake 才会注册下面
两项；它们不参与默认构建。

1. `gui_smoke.ps1`：启动 `nogo_gui.exe`，按进程 ID 枚举窗口，确认主窗口和
   棋手页已创建；样例数据只读加载，启动前后文件 SHA-256 不变；通过
   `WM_CLOSE` 正常退出并检查退出码为 0。
2. `gui_add_smoke.ps1`：在临时数据目录启动 GUI，点击“新建”，通过真实控件
   填写 P005 的五项字段并点击“保存”；检查 `players.txt` 中出现
   `P005 职业 测试五 一段 无`，并确认没有意外模态对话框。

GUI 测试通过 `EnumWindows` + 进程 ID 查找窗口，使用 `Process.Start` 启动
进程，避免 PowerShell 中 `FindWindow` 和 `Start-Process -PassThru` 的
不一致行为。2026-12-17 开启 GUI 后实测 CTest 4/4 通过；默认和 GUI 构建各
连续重复运行 5 轮均通过，GUI 全量 CTest 单次约 2.9~3.2 秒。
