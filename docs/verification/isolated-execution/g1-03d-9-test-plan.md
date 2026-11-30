# G1-03d-9 受控非零退出失败路径

仅扩展[进程集成测试](<../../../tests/SingleDownloadProcessTests.cpp>)：使用已有隔离helper，在Running且启动计数为1后写finish.failure标记，由helper正常退出但返回7；未请求停止。等待真实引擎downloadFailed映射到领域Failed，核对执行占用释放、token不变、所有后续控制拒绝、未自动重启，以及关闭后保持Failed。

未改生产代码、helper、CMake、GUI、版本或Cookie。仍固定测试URL、独占QTemporaryDir、VideoOnly且不合并，helper不联网/创建子进程/读凭证，不启动FFmpeg或FFprobe，不处理用户媒体。

## 验证证据与边界

助手VS x64 Debug增量构建成功、CTest10/10通过；受控测试实际输出`SingleDownloadProcess: 39 checks, 0 failures`，另连续5次均通过、退出0。全套合计2187 checks/0 failures。独立只读审查在本步限定范围内无阻断项；最终增量逐项复核。沙箱初始化Win32 5后经单次许可隔离外运行，未改系统权限/执行策略。验证的是受控非零退出→失败状态的真实链路，不等于网络错误/真实站点/字幕后处理错误/崩溃/FailedToStart/停止失败恢复或复杂子进程已覆盖。该用例通过源码固定退出7驱动，没有直接暴露或断言领域接口中的退出码字段（领域尚不保存退出码）。不把进程正常退出等同于下载成功。

## 用户操作

没有必须重复的人工验证，不要求下载或重导凭证。可选复验：VS配置x64-debug，等待配置结束，“生成→全部生成”，启动项single_download_process_tests，Ctrl+F5，预期输出`SingleDownloadProcess: 39 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加，无断点/改变量要求。不单独启动controlled_ytdlp，不复制helper到主程序目录，不改PATH或测试目录。

失败停该项，反馈目标名、FAIL文本及退出码，不提供Cookie/Token原文，不清理媒体/凭证或修改Windows权限/执行策略。

```text
F1. 受控非零退出测试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

完成后停在测试证据检查点，不自动生产接入；下一候选为独立凭证生命周期契约设计（不读取真实凭证），实施前另行明确小步范围。
