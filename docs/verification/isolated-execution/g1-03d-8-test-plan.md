# G1-03d-8 受控活动进程关闭验证

## 范围

仅扩展[受控helper](<../../../tests/ControlledYtDlp.cpp>)及[集成测试](<../../../tests/SingleDownloadProcessTests.cpp>)，不改生产源码/CMake/GUI/版本，不接Cookie。

helper在独占临时目录写自身PID，写完后才发布启动计数就绪标记。驱动等待Running和就绪后，读取PID并以SYNCHRONIZE权限打开对应Windows进程句柄；关闭前要求句柄未触发，close或析构后要求同一句柄在5秒内触发。不是全局进程扫描，也不使用PID重新查询来推断退出；不终止其他进程。

两条正向路径：

1. 运行中显式close：资源关闭；token及最后Running快照保留，不合成取消/成功；控制拒绝、重复close幂等；对应helper实际退出。
2. 运行中销毁owner：调用实际析构，独占helper进程实际退出。

owner始终先于本次QTemporaryDir销毁，进程观察句柄RAII关闭；临时目录只包含测试标记，不含用户媒体/凭证。保持之前启动/停止/确认取消/继续/退出成功测试。helper仍隔离输出在controlled-process子目录，不联网、不创建子进程；不启动FFmpeg/FFprobe或读取Cookie。

## 证据与限制

助手VS x64 Debug增量构建成功，CTest10/10通过；受控进程测试扩为`SingleDownloadProcess: 32 checks, 0 failures`，另连续5次全部通过、退出0。全套断言总数为2180。独立只读审查在限定范围内无阻断项。沙箱初始化Win32 5后经单次许可隔离外执行，未改Windows权限或执行策略。Git检查确认当前目录非仓库，未取得历史基线diff；双路径git diff产生的是两文件间比较，不能当作改动差异，最终依据逐项编辑记录和静态复核。此验证只覆盖单个受控helper的真实活动关闭，不证明复杂子进程树、真实yt-dlp/FFmpeg后处理关闭、停止失败恢复、强制终止驱动/断电残留、跨线程或凭证清理可靠。

close保留Running领域快照是已约定的放弃语义，应同时查看isClosed；并不表示关闭后还有引擎运行，也不适合直接推广到共享路由/调度器。原引擎析构可能阻塞等待，本步没有改变为异步关闭，不承诺严格UI延迟上界。

## 用户操作

助手先完成自动构建、全套测试及重复时序测试。没有必须重复的人工测试；不要求再次真实下载/中途关闭主程序。

可选复验：VS配置x64-debug，等待配置完成，“生成→全部生成”；启动项single_download_process_tests，Ctrl+F5，预期输出`SingleDownloadProcess: 32 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无需断点/改变量/输入链接或凭证。不要单独启动controlled_ytdlp，也不要复制测试helper到生产目录。

失败停该项，反馈目标、FAIL文本及退出码；不删除媒体/凭证、不改Windows权限或执行策略。

```text
A1. 受控活动关闭测试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

本步停在助手验证检查点；不自动接凭证或生产路径。
