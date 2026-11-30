# G1-03d-4 独立单次执行绑定

## 范围

新增[执行声明](<../../../src/infrastructure/ytdlp/SingleDownloadExecution.h>)、[实现](<../../../src/infrastructure/ytdlp/SingleDownloadExecution.cpp>)、[测试](<../../../tests/SingleDownloadExecutionTests.cpp>)及CMake独立目标，不链接主程序。

SingleDownloadExecution构造顺序：纯映射并拒绝浏览器认证 → 创建私有路由 → 入队/领取一个请求 → 专用引擎 → 绑定固定token信号桥。构造不启动下载；start只允许调用真实引擎一次，返回true仅表示已发起调用，不代表成功。同步校验失败由已连接的信号桥更新对应项目，snapshot提供状态与请求副本。路由和引擎不对外暴露，不复用sender。

析构先拆桥，随后专用引擎按原流程销毁，最后释放路由；析构表示放弃此独立owner，不伪造成功或取消。始终同线程构造/使用/销毁；start/snapshot检查调用线程。没有Cookie文件路径绑定，非空cookieBrowser明确抛invalid_argument，不静默丢弃认证。

没有停止/继续、重试、结果/进度/日志转发、凭证租约、调度、主窗口接入或批量取消策略。有效配置可真正启动下载，但本轮不测试该路径，不建议将此独立owner直接用于生产。运行中关闭、复杂进程树、停止失败、播放列表阶段、异常/资源耗尽及跨线程误用仍需另步处理；原引擎析构等待不构成全进程树已停止保证。

## 助手验证及安全边界

离线测试使用example.invalid URL，且保存目录固定为空。真实startDownload在找不到工具或空目录处同步拒绝，均发生在mkpath/FFmpeg检测/凭证访问/QProcess启动之前；不依赖网络失败来保证离线。不要把此测试目录改为可用目录。测试不改PATH、不运行外部工具、不联网、不创建媒体目录、不读写Cookie。

独立只读审查未发现本步范围内阻断项。助手VS x64 Debug增量构建成功、CTest9/9通过；新测试实际输出`SingleDownloadExecution: 15 checks, 0 failures`，退出0。命令沙箱初始化Win32 5后经单次许可隔离外执行，未修改Windows权限/执行策略；可选WrapVulkanHeaders缺失未阻止构建，未安装组件。不把同步失败路径通过当成真实下载成功路径通过。认证拒绝仅指浏览器Cookie来源和不提供Cookie文件绑定，不声称识别URL中的任意认证信息。

## 用户验收结果（2026-11-14）

用户反馈X1（VS x64-debug编译）、X2（执行绑定及真实引擎同步失败）、X3（一次启动/会话隔离/认证拒绝）、X4（原八套离线回归）、X5（主程序冒烟回归）全部通过；无未测子项、无不通过项、无其他补充。用户未另外运行CTest；9/9仍仅为此前助手执行证据。

G1-03d-4按指定场景验收通过并收尾。该反馈不覆盖独立执行绑定的真实下载成功、运行中关闭、复杂进程树或跨线程误用分支，也不表示已接入生产。后续仍需补停止/关闭与凭证生命周期契约；本次仅同步验收记录，不自动启动下一源码步骤。

## 人工验收

不需要管理员，不修改Windows权限/执行策略，不清理构建目录、不删除旧媒体或凭证。

1. X1 编译：VS打开本项目，选择x64-debug，等待CMake配置完成，菜单“生成→全部生成”。预期无错误；新启动项不存在时先反馈配置错误，不清理目录。
2. X2 绑定与同步失败：启动项选single_download_execution_tests，Ctrl+F5运行，预期最终输出`SingleDownloadExecution: 15 checks, 0 failures`、退出0。无需提供链接、保存目录或凭证，不修改测试中的空目录。
3. X3 一次启动/隔离/认证拒绝：和X2同一次运行，无第二入口，核对最终全部通过。覆盖构造不启动、独立会话、同步失败释放占用、第二次start拒绝、认证与映射错误提前拒绝。
4. X4 原八套离线回归：分别选择download_signal_bridge_tests（27/0）、download_event_router_tests（52/0）、automatic_format_sort_tests（8/0）、download_request_mapper_tests（644/0）、serial_download_session_tests（187/0）、download_request_tests（38/0）、session_item_lifecycle_tests（1004/0）、format_selection_policy_tests（150/0），Ctrl+F5，均退出0。助手CTest与用户执行证据分开，用户不必另跑CTest。
5. X5 主程序冒烟：切回YtdlpGuiRelease_2.0，Ctrl+F5；已有授权成功样例、新空输出子目录，核对单视频正常下载、批量已验收排序/产物可播放、停止继续同D编号、确认取消后新下载新D编号、批量确认取消整批不启动剩余项。等进程与后处理结束再判断；无新增GUI是预期。缺样例子项留空，不重导凭证、不删旧媒体。

Ctrl+F5不附加调试器，F5附加；本步无断点/改变量要求。失败时停止该项，反馈编号、目标名、脱敏错误或退出码，不提供真实Cookie/Token。

```text
X1. VS x64-debug编译：通过 / 不通过
X2. 执行绑定及真实引擎同步失败：通过 / 不通过
X3. 一次启动/会话隔离/认证拒绝：通过 / 不通过
X4. 原八套离线回归：通过 / 不通过
是否另外运行CTest：
X5. 主程序冒烟回归：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

本步验收前不启动下一源码步骤。后续需先补停止/关闭及凭证生命周期契约，再讨论生产接入；G1-03整体仍未完成。
