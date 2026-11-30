# G1-03d-5 显式关闭／放弃执行契约

## 范围与边界

仅修改[执行声明](<../../../src/infrastructure/ytdlp/SingleDownloadExecution.h>)、[实现](<../../../src/infrastructure/ytdlp/SingleDownloadExecution.cpp>)和[原执行测试](<../../../tests/SingleDownloadExecutionTests.cpp>)，不新增测试入口、不改引擎/主窗口/CMake或生产路径。

增加close()/isClosed()；专用引擎改为独占指针，close先拆桥再销毁引擎，重复close无副作用。关闭后start返回false，token和snapshot仍可读取。保存独立owner线程身份，start/snapshot/close/isClosed检查线程；构造/析构仍须同线程，未验证跨线程误用。

close是放弃owner，不是确认取消或证明进程树已停止；不合成领域终态、不释放领域占用。未启动即关闭时快照仍为Preparing且占用，这是最后已观察的领域状态，须结合isClosed理解，不代表仍有引擎运行。失败后关闭保留Failed。析构使用同一拆桥/销毁顺序，运行中的原引擎可能kill/wait且暂时阻塞；不保证全进程树退出，也不是异步关闭实现。当前不支持继续使用已关闭owner。

未准备Cookie、不改变认证拒绝，不实现停止询问/继续/重试/调度/GUI。真实下载、运行中关闭、停止失败、子进程及凭证生命周期未验证，不能把本步当生产关闭安全已修复。

## 助手证据

离线测试仍固定空输出目录，让真实引擎在外部进程启动前同步拒绝，不依赖网络失败，不创建媒体目录、不启动工具、不联网或读写Cookie。不要把测试目录改成可用目录。

助手VS x64 Debug增量构建成功，实际输出`SingleDownloadExecution: 25 checks, 0 failures`、退出0；CTest9/9通过。独立只读审查在本步限定范围内无阻断项。命令沙箱初始化Win32 5后经单次许可隔离外运行，未修改Windows权限或执行策略。未运行真实下载或活动进程关闭测试。

## 用户验收结果（2026-11-14）

用户反馈C1（VS x64-debug编译）、C2（显式关闭/幂等/关闭后禁止启动）、C3（状态保留/不伪造终态/独立隔离）、C4（原八套离线回归）、C5（主程序冒烟回归）全部通过；无未测子项、无不通过项、无其他补充。用户未另外运行CTest；9/9仍仅为此前助手执行证据。

G1-03d-5按指定场景验收通过并收尾。该反馈不覆盖独立执行绑定的活动进程关闭、全进程树退出或跨线程误用，也不表示生产关闭安全已修复。停止询问/继续、凭证生命周期及生产接入仍待后续；本次仅同步验收记录，不自动启动下一源码步骤。

## 人工验收

1. C1 编译：VS本项目选择x64-debug，等待CMake配置结束，“生成→全部生成”，预期无错误。无需管理员、不改Windows权限/执行策略、不清理构建目录或删除媒体/凭证。
2. C2 关闭行为：启动项仍选single_download_execution_tests，Ctrl+F5，最终应输出`SingleDownloadExecution: 25 checks, 0 failures`、退出0。无新增入口，不需输入链接/目录/凭证或修改变量。
3. C3 状态与隔离：同C2一次运行，覆盖关闭前未启动、重复关闭、关闭后禁止启动、保留快照/token、不伪造终态和另一个owner不受影响。真实运行中关闭不在此测试范围。
4. C4 原八套回归：分别选download_signal_bridge_tests（27/0）、download_event_router_tests（52/0）、automatic_format_sort_tests（8/0）、download_request_mapper_tests（644/0）、serial_download_session_tests（187/0）、download_request_tests（38/0）、session_item_lifecycle_tests（1004/0）、format_selection_policy_tests（150/0），Ctrl+F5，均应退出0。CTest可不另跑，用户/助手证据分开。
5. C5 主程序冒烟：启动项YtdlpGuiRelease_2.0，Ctrl+F5。已有授权样例、新空输出子目录，核对单视频、批量排序/产物可播放、停止继续同D编号、取消后新下载新D编号、批量确认取消整批不启动剩余项。等进程和后处理结束；无新增GUI是预期。缺样例子项留空，不重导凭证或删除旧媒体。本轮不要求主动在下载中强制关闭窗口。

Ctrl+F5不附加调试器，F5附加；无需断点。失败停对应项，反馈编号、目标、脱敏错误/退出码，不提供Cookie/Token正文。

```text
C1. VS x64-debug编译：通过 / 不通过
C2. 显式关闭/幂等/关闭后禁止启动：通过 / 不通过
C3. 状态保留/不伪造终态/独立隔离：通过 / 不通过
C4. 原八套离线回归：通过 / 不通过
是否另外运行CTest：
C5. 主程序冒烟回归：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

等待反馈后再确定停止询问/继续契约，凭证生命周期和生产接入仍未实施，不自动开展下一源码步骤。
