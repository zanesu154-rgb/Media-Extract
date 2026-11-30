# G1-03a 会话身份与生命周期内核

## 范围与实现

2026-11-12，用户确认首个小步骤后实施。新增 `src/domain/SessionItemLifecycle.h/.cpp` 和独立 `tests/SessionItemLifecycleTests.cpp`，CMake 新增 `session_item_lifecycle` 静态库、`session_item_lifecycle_tests` 及同名 CTest 注册。库仅依赖 Qt Core，未链接主程序；不接主窗口、引擎、GUI 或串行控制器。

- 非零 ItemId 由未来会话 owner 分配且保证会话内唯一；不是持久化 ID 或 P/D 编号。AttemptId 是项目内递增编号，事件必须携带该次尝试启动时捕获的 item+attempt，不得在回调时查询当前值补填。
- Pending 通过 beginAttempt() → Preparing；Preparing → Running / Failed / StoppingForDecision；Running → PostProcessing / Succeeded / Failed / StoppingForDecision；PostProcessing → Succeeded / Failed / StoppingForDecision。
- StoppingForDecision 仅接受 AwaitingDecision；停止过程的进程退出不直接当成功/失败。AwaitingDecision 可确认 Cancelled，或 beginAttempt() 保留 ItemId、递增 AttemptId 后回到 Preparing。
- Preparing、Running、PostProcessing、StoppingForDecision、AwaitingDecision 均报告占用执行位置。Pending 和三个终态不占用。这里只报告状态，不调度其他对象，不提供全局互斥。
- 三个终态不可覆盖或重新启动；重复/非法转换、零或错误身份、旧尝试事件拒绝且不变更状态。拒绝转换返回 false；不能开始尝试返回空 optional。
- 无 URL、配置快照、格式列表、输出集合或凭证数据。参数快照和凭证绑定另步设计，不能长期保存临时 Cookie 路径。无历史、并发或终态重试；失败后重试如何建立项目另议。

主窗口和引擎源码、实际下载参数、精确 ID/流证据、批量表达式/FPS、字幕白名单、Cookie 准备清理、浏览器优先级、停止继续/取消、P/D、脱敏、布局、设置及版本 0.6.3 均未修改。当前生产路径尚未获得该内核的状态保护。后续适配器必须把实际停止完成映射为 AwaitingDecision，并另行处理停止失败，不直接机械映射所有引擎状态。

## 助手实际证据

- 当前目录执行 git status 返回 not a git repository，不假定存在提交点；没有搬迁/删除旧源码，没有自动提交。
- 最初命令被沙箱授权初始化阻断；单次经授权的权限诊断脚本又被执行策略阻止，未执行修复。用户切到完全权限后正常核对和开发，没有改变权限或执行策略。
- 构建命令首轮因 cmd 引号失败，修正命令引号后，使用 VS 2026 Professional 的 VsDevCmd x64 环境执行 `cmake --build out/build/x64-debug` 成功，CMake 自动重新生成。主程序及原测试保留增量构建结果，新内核及测试编译/链接成功；不是全量清理重编。
- CMake 提示缺少可选 WrapVulkanHeaders，但配置/构建返回 0；未为此安装组件。
- 直接运行新测试：`SessionItemLifecycle: 1004 checks, 0 failures`。
- 直接运行原测试：`FormatSelectionPolicy: 150 checks, 0 failures`。
- 执行 `ctest --test-dir out/build/x64-debug --output-on-failure`：session_item_lifecycle、format_selection_policy 两项均通过，2/2。该证据是本轮当前构建的 CTest 路径通过，不追记为此前步骤当时已实测。
- 主审与独立只读审查均未发现本步阻断项。静态结论不替代运行验证。

## 已覆盖与未覆盖

离线覆盖固定 9×9 状态矩阵、终态/占用分类、允许/拒绝 beginAttempt、零/错误项目和尝试 ID、拒绝后数据不变、一次终态、停止后继续的新尝试及旧 token 拒绝、不同项目相同尝试编号隔离、准备/运行/后处理失败。

未覆盖：quint64 最大值防溢出分支（不暴露改内部计数的测试接口，不要求手改变量），连续多轮停止/继续、新内核接入真实进程后的事件与停止失败、跨对象调度互斥及所有站点/凭证边界。现有生产路径的指定人工冒烟已通过，见下方反馈；不等于新内核已接生产。对象可复制；副本可作纯值快照，但 owner 不得把同一 ID 的多个副本当成独立可执行项目。

## VS 验收步骤（未测留空）

准备：VS 打开当前文件夹，选择 x64-debug，等待 CMake 重新配置，生成→全部生成。不需要清理构建目录，不删除已有媒体/凭证。若看不到新目标，先重新配置，不把“未发现测试”记作通过。

1. **G1-03a-1 编译：** 主程序、原测试及新测试均构建成功。主程序本轮未接内核，界面应无新增变化。
2. **G1-03a-2 一次终态：** 选择 session_item_lifecycle_tests 启动项，Ctrl+F5；应输出 `1004 checks, 0 failures` 且退出码 0。固定矩阵包含正常完成、准备/运行/后处理失败及确认取消；终态不可再次改写。
3. **G1-03a-3 停止/待决定契约：** 同一离线运行覆盖停止中/待决定仍占用，拒绝新尝试覆盖停止中；待决定继续保留项目并递增尝试，取消才终态。无需真实下载或断点。
4. **G1-03a-4 事件关联：** 同一离线运行覆盖错误 ID、旧尝试、重复终态拒绝和数据不变。无需输入真实链接/凭证。F5 会附加调试器，Ctrl+F5 不附加；本步不要求断点或修改变量。
5. **G1-03a-5 原离线与 CTest：** 原 format_selection_policy_tests 用 Ctrl+F5 运行，应为 `150 checks, 0 failures`。测试资源管理器若可用，另运行两项 CTest 并区分反馈；也可在已初始化 VS 环境中执行上述 ctest 命令。纯内存测试不启动 yt-dlp、不联网、不读凭证。
6. **G1-03a-6 现有路径冒烟：** 切回主程序 Ctrl+F5，用已有且有权下载的成功样例及新测试子目录验证：正常单视频、停止后继续、确认取消后新下载、两链接批量。保持原格式确认、文件保留和 P/D 表现；不要求为测试导入/清空凭证或制造系统故障。等待进程和后处理完成再判成功。助手本轮未运行此项。

```text
G1-03a-1. 编译：通过 / 不通过
G1-03a-2. 一次终态离线用例：通过 / 不通过
G1-03a-3. 停止与待决定离线用例：通过 / 不通过
G1-03a-4. 身份与迟到事件离线用例：通过 / 不通过
G1-03a-5. 原测试与CTest：通过 / 不通过
测试方式及未测子项：
G1-03a-6. 主程序冒烟回归：通过 / 不通过
未测子项：

不通过项说明（编号＋现象）：
其他补充：
```

## 用户反馈与收尾（2026-11-12）

- G1-03a-1：VS x64-debug 编译通过。
- G1-03a-2/3/4：一次终态、停止与待决定、身份与旧事件离线用例均通过。
- G1-03a-5：原格式/字幕测试通过；用户明确未另行运行 CTest。助手此前 CTest 2/2 通过的证据单独保留，不记作用户执行。
- G1-03a-6：主程序冒烟回归通过，未列未测子项，覆盖指定正常单视频、停止继续、取消后新下载和两链接批量。
- 无不通过项，其他补充为“无”。本步按指定反馈场景通过并收尾；上述未覆盖边界继续保留。

## 返回点

本步状态：G1-03a指定场景通过并收尾；G1-03整体未完成。下一候选为G1-03b最小请求/参数快照，先给方案并取得授权，不自动实施控制器或入口接入。

如本步失败，先修本步；需要撤回时只撤本步新增文件及 CMake 对应增量，先核对用户后续改动。不整覆盖主窗口/引擎，不撤回 G1-01/02，不删除媒体、凭证或构建目录来恢复。
