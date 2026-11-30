# G1-03d-22 受控消费者超时终止

在同一测试exe添加timeout子模式，故意Sleep且不打开文件；父进程等待100ms超时后kill并waitForFinished，必须确认NotRunning，才进入后续文件清理。仅结束本次启动的子进程，不扫描或终止其他进程。CTest总超时调至60秒以容纳保守等待。

这是测试子进程超时kill/reap正向覆盖，不证明真实下载进程树停止，也不证明卡死文件系统IO总有严格时限。模式为内部测试，不分发为外部文件工具。助手最终VS x64 Debug构建成功、CTest17/17通过，全套2439 checks/0 failures；消费者实际15 checks/0 failures，额外连续5次通过、退出0，无Residual。独立审查限定范围无阻断。没有child-ready握手，证据为启动后100ms未退出并被确认回收，不精确证明已运行至Sleep。命令经单次许可隔离外执行，未改系统权限。用户无需重复测试。
