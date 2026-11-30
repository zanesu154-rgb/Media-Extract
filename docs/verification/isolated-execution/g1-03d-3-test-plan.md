# G1-03d-3 独立 Qt 生命周期信号桥接

## 范围与契约

新增[桥声明](<../../../src/infrastructure/ytdlp/DownloadSignalBridge.h>)、[实现](<../../../src/infrastructure/ytdlp/DownloadSignalBridge.cpp>)及[离线测试](<../../../tests/DownloadSignalBridgeTests.cpp>)，CMake新增独立库和测试；未链接主程序，未改真实引擎源码。

桥在启动前绑定一个固定RouteToken并持有路由共享所有权，回调不得读取当前token补填。每个尝试必须使用独立引擎sender，不能把复用引擎的迟到内部回调当成已隔离。桥和引擎及外部路由操作必须始终在同一线程；构造拒绝空路由/不同线程引擎，不支持构造后迁移或跨线程调用。

- downloadStarted → Started。
- stateChanged仅映射PostProcessing和StoppingForDecision；忽略Downloading及终态/AwaitingDecision状态通知。
- downloadStoppedForDecision → StoppedForDecision。
- downloadFinished/downloadFailed/downloadCancelled → Finished/Failed/Cancelled。
- 路由拒绝的重复、迟到或不支持事件不升级为失败。不转发路径、错误正文、进度或日志。
- 桥析构断开连接；空闲sender先销毁不会合成终态。运行中sender销毁可能触发原有进程回调，须在后续执行绑定中单独设计拆桥/销毁顺序。

没有执行绑定、凭证准备、主窗口接入、自动调度或批量取消策略。直接cancelDownload、停止失败及关闭流程没有完整领域契约，不能将本桥直接替换生产回调。主程序冒烟通过也不能证明生产迟到事件已修复。原状态机后处理不可回退Running；列表多视频阶段仍须另行设计。

## 助手验证

独立只读审查未发现本步范围内阻断项。测试实例化真实引擎对象，仅同步调用Qt信号方法；构造只查找可执行文件，不调用startDownload/控制方法，不启动外部工具、不联网、不读写Cookie。

助手VS x64 Debug增量构建成功，实际输出`DownloadSignalBridge: 27 checks, 0 failures`，退出0；CTest8/8通过。可选WrapVulkanHeaders缺失未阻止配置/构建，未安装组件。命令沙箱初始化Win32 5后经单次许可隔离外运行；一次cmd引号错误导致命令未启动编译，改用工作区辅助脚本后构建与测试成功。未修改Windows权限/执行策略。

异线程构造拒绝分支、构造后对象迁移、队列回调、运行中sender析构、真实进程竞态/停止失败/凭证清理未运行验证。

## 用户验收结果（2026-11-14）

用户反馈B1（VS x64-debug编译）、B2（Qt生命周期信号映射）、B3（固定token隔离及桥生命周期）、B4（原七套离线回归）、B5（主程序冒烟回归）全部通过；无未测子项、无不通过项、无其他补充。用户未另外运行CTest；8/8仍仅为此前助手执行证据。

G1-03d-3按指定场景验收通过并收尾。上述通过不扩大到前述未运行分支，也不表示桥已接入生产或生产迟到回调已修复。执行绑定/生产接入仍未实施；本次仅同步验收记录，不自动启动下一源码步骤。

## 人工验收

不需管理员、不改Windows权限或执行策略，不删构建目录、媒体或凭证。

1. B1 编译：VS打开本项目，选择x64-debug，等待CMake配置结束，菜单“生成→全部生成”。预期无生成错误。新启动项未出现时先查看配置错误，不清理目录。
2. B2 信号映射：启动项选download_signal_bridge_tests，Ctrl+F5运行，检查最终输出`DownloadSignalBridge: 27 checks, 0 failures`及退出码0。无链接、凭证、断点或改变量要求。
3. B3 身份/生命周期：与B2同一次运行，无第二入口，覆盖旧sender/旧尝试、跨会话/错误身份、一次终态、停止待决定占用、桥/空闲sender销毁及共享所有权。
4. B4 原七套回归：分别选择download_event_router_tests（52/0）、automatic_format_sort_tests（8/0）、download_request_mapper_tests（644/0）、serial_download_session_tests（187/0）、download_request_tests（38/0）、session_item_lifecycle_tests（1004/0）、format_selection_policy_tests（150/0），Ctrl+F5运行，均应退出0。用户可不另跑CTest，执行者证据分别记录。
5. B5 主程序冒烟：切回YtdlpGuiRelease_2.0，Ctrl+F5；使用已有授权样例与新空输出子目录，核对单视频下载、批量排序与可播放产物、停止后继续沿用同D编号、取消后新下载使用新D编号、批量确认取消整批不启动剩余项。无新增GUI是预期。等待进程和后处理结束；缺样例子项留空，不删除旧媒体或重新导入凭证。

Ctrl+F5不附加调试器；F5附加调试器。本步无断点要求。失败时停止对应项，反馈目标、编号、脱敏错误/退出码；不索取Cookie/Token正文。

```text
B1. VS x64-debug编译：通过 / 不通过
B2. Qt生命周期信号映射：通过 / 不通过
B3. 固定token隔离及桥生命周期：通过 / 不通过
B4. 原七套离线回归：通过 / 不通过
是否另外运行CTest：
B5. 主程序冒烟回归：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

验收后再确定最小执行绑定步骤，不自动接Cookie/GUI，不把独立桥通过等同于G1-03整体完成。
