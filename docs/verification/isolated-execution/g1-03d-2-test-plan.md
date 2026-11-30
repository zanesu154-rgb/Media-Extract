# G1-03d-2 独立语义事件路由

## 范围

新增src/application/DownloadEventRouter.h/.cpp、tests/DownloadEventRouterTests.cpp及CMake独立库/测试。router独占已有SerialDownloadSession，不可复制/移动。每个router生成QUuid会话标识，与item/attempt组成RouteToken；claim/resume返回请求副本及token，未来回调须捕获该token，不能收到事件后读取当前token补填。

Started→Running、PostProcessing→PostProcessing、StopRequested→StoppingForDecision、StoppedForDecision→AwaitingDecision、Finished/Failed/Cancelled→对应终态；合法性由既有生命周期检查。跨会话、错误item/attempt、旧尝试、重复终态和非法事件拒绝且不改变状态。停止中/待决定占用，继续保留会话/项目并增加尝试，终态不自动启动下一项。

这是语义事件协议，不是QObject引擎信号接线；不直接把所有stateChanged机械映射。未来终态必须由生命周期完成/失败/取消信号驱动，避免stateChanged与downloadFinished双结算。QUuid是路由标识，不是身份认证/秘密，不声称数学绝对无碰撞。取消仅项目级；批量取消整批、真实停止失败/进程退出、凭证租约/清理、P/D、自动调度和线程安全尚未接入。本步不能宣称生产迟到事件已修复。

主窗口/真实引擎/排序/下载参数/Cookie/GUI/设置/版本均不变；原领域和会话内核未改，不链接主程序。

## 助手实际证据与限制

VS x64 Debug增量构建成功，新测试DownloadEventRouter 52 checks/0 failures，CTest7/7（含原六套）通过；可选WrapVulkanHeaders缺失未阻止配置，未安装组件。命令沙箱初始化Win32 5后经单次许可隔离外执行，没有修改Windows权限。独立只读审查无阻断项。未运行真实解析/下载；没有真实信号桥接，不把离线成功当生产事件安全已完成。

重复PostProcessing由原状态机拒绝，不自动当故障；未来桥接须区别重复通知和真实失败。Cancelled只从AwaitingDecision接受，直接取消/关闭/停止失败路径须另步设计。UUID非绝对无碰撞保证；原计数耗尽/分配失败和长会话资源限制未覆盖。

## 用户验收结果（2026-11-14）

用户反馈E1（VS x64-debug编译）、E2（会话隔离/错误身份离线用例）、E3（停止继续/一次终态/旧事件离线用例）、E4（六套原离线回归）、E5（主程序冒烟回归）全部通过；无未测子项、无不通过项、无其他补充。用户没有另外运行CTest；上文CTest7/7仍仅为助手执行证据。

G1-03d-2按指定场景验收通过并收尾。主程序冒烟通过不代表独立路由已接入生产，也不证明生产迟到回调已修复。真实信号桥接、执行绑定及生产接入仍未实施；本次仅同步验收记录，不自动启动下一源码步骤。

## 验收步骤

1. E1：VS打开项目，配置x64-debug，等待CMake配置，生成→全部生成。不清理目录、不删媒体/凭证，不需管理员。新启动项download_event_router_tests不出现时先查看配置错误，不删目录重置。
2. E2：选download_event_router_tests，Ctrl+F5；应输出`DownloadEventRouter: 52 checks, 0 failures`，退出0。验证相同局部ID的两个会话互不串、空/错误身份拒绝和数据不变，无真实链接/凭证或下载。
3. E3：与E2同一次运行，无第二入口。覆盖停止/待决定阻止下一项、继续新尝试、旧事件拒绝、成功/失败/取消一次终态、下一项显式领取。F5附加调试器，Ctrl+F5不附加，本步无断点或改变量要求。
4. E4：运行现有六套离线测试：automatic_format_sort_tests 8/0、download_request_mapper_tests 644/0、serial_download_session_tests 187/0、download_request_tests 38/0、session_item_lifecycle_tests 1004/0、format_selection_policy_tests 150/0，Ctrl+F5。CTest助手执行与用户执行分别记，用户可不重复。
5. E5：切主程序YtdlpGuiRelease_2.0，Ctrl+F5，用已有授权成功样例、新空输出子目录冒烟：正常单视频、批量排序与播放、停止继续同D编号、取消后新下载新D编号、批量确认取消整批不启动剩余项。无新增GUI预期。缺样例留空，不重新导入/清空凭证，不删除旧媒体。进程与后处理结束再判断，失败停该项反馈脱敏错误。

```text
E1. VS x64-debug编译：通过 / 不通过
E2. 会话隔离/错误身份离线用例：通过 / 不通过
E3. 停止继续/一次终态/旧事件离线用例：通过 / 不通过
E4. 六套原离线回归：通过 / 不通过
是否另外运行CTest：
E5. 主程序冒烟回归：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

先验收此独立层，再提真实引擎桥接的最小步骤；不自动接Cookie/GUI或重写控制器。撤回只针对本次新增三个源码/测试文件与CMake增量，先核对后续用户改动，不撤回排序和既有内核，不删用户媒体/凭证/构建目录恢复。
