# G1-03d-7 本地受控进程正向验证

## 本步范围

仅新增[受控helper](<../../../tests/ControlledYtDlp.cpp>)、[集成测试](<../../../tests/SingleDownloadProcessTests.cpp>)及[CMake](<../../../CMakeLists.txt>)测试目标。未改生产源码，不接主窗口或Cookie。

Windows构建将helper命名为yt-dlp.exe，与测试驱动一同输出到构建目录controlled-process子目录；主程序输出目录及用户工具不变。引擎沿用原本“应用目录优先”的查找规则，驱动启动前检查本目录helper存在，避免缺helper时落到PATH真实工具。不要把helper复制到主程序目录或当作真实yt-dlp使用。

helper不联网、不创建子进程、不读取凭证，只接受固定example.invalid/controlled-process链接与测试独占临时目录的permission标记。保存目录为QTemporaryDir独占创建；helper写启动计数，等待测试成功标记或被引擎停止，20秒兜底退出。测试使用VideoOnly且禁止合并/封面/元数据，避免FFmpeg/FFprobe执行。测试临时目录由自身销毁清理，不删除用户媒体或外部工具。

## 覆盖

- 真实QProcess启动及downloadStarted到Running。
- stopForDecision实际终止helper，等待真实finished到AwaitingDecision；待决定占用、重复停止拒绝。
- 确认取消调用真实引擎，Cancelled终态及重复决定拒绝。
- 继续创建新引擎，session/item保持、attempt递增；helper计数验证第二次实际启动。
- 旧token决定拒绝，helper正常退出到Succeeded，成功后不再启动。
- 终态后显式关闭。

不是Qt信号注入，不使用friend。但helper不产生实际媒体，成功仅表示进程退出0，不能证明真实yt-dlp媒体下载/断点续传/后处理成功。未测试活动进程关闭、子进程树、停止失败/超时恢复、凭证、跨线程或资源耗尽。

## 执行与证据

助手VS x64 Debug增量构建成功，CTest10/10通过；新测试另外连续执行5次，每次实际输出`SingleDownloadProcess: 22 checks, 0 failures`、退出0。独立只读审查在本步范围内无阻断项。全套断言总数为原2148加新22，即2170。可选WrapVulkanHeaders缺失未阻止配置/构建，未安装组件。沙箱初始化Win32 5后经单次许可隔离外执行，未修改Windows权限或执行策略。

旁置helper只检查存在，不做内容认证，安全前提是使用本次标准构建产物，不能手动换成真实工具；硬超时/强制结束后的清理与残留未验证，不能宣称零残留。

本步以助手自动构建/执行为主，不要求用户重复已有九套测试或主程序下载冒烟。若用户希望本地复验：VS配置x64-debug，等待CMake配置，“生成→全部生成”；启动项single_download_process_tests，Ctrl+F5。预期输出`SingleDownloadProcess: 22 checks, 0 failures`并退出0，不输入链接/凭证、不改目录或PATH。不要启动controlled_ytdlp目标（helper单独运行会主动拒绝并退出）。Ctrl+F5不附加调试器；F5附加，无断点或改变量要求。

若失败停止该项，反馈目标名、输出FAIL文本及退出码，不重装、不清理媒体/凭证、不改Windows权限或执行策略。

```text
P1. 本地受控进程测试（可选复验）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

用户再次强调“你能做的都做一遍”后，已将“助手先完成可安全执行的全部相关验证，不把已测项目重复交给用户必测”的习惯写入项目开发约定。本次未改源码，重新增量构建成功（无待编译项），CTest10/10再次通过（2.11秒），受控进程另外重复5次再次全部通过（2.29秒），退出0；不把耗时当下载性能。没有新增必须由用户操作的验收项，用户复验仅可选。

本步完成后停在证据检查点，不自动接Cookie或生产GUI；下一步另行确定。
