# G1-03d-21 受控外部消费者文件共享兼容

新增测试独立可执行程序：父模式持有测试虚构文件READ/WRITE/DELETE句柄但不共享DELETE，子模式由同一exe QProcess启动，不联网、不读凭证。子模式分别申请兼容READ/WRITE/DELETE共享和不兼容READ/WRITE共享；前者验证固定虚构字节并同内容写回/flush，后者预期准确ERROR_SHARING_VIOLATION。

子进程只用于测试文件共享语义，不模拟完整yt-dlpCookie读写、临时文件替换或FFmpeg。固定正常目录无攻击注入，自动递归清理关闭；确认子进程结束后父原句柄标记关闭并检查固定路径及空目录。不能据此放宽生产共享选项或宣称真实工具兼容。

助手VS x64 Debug构建成功，CTest17/17通过；消费者测试实际输出`FictionalConsumerSharing: 12 checks, 0 failures`、额外连续5次通过，退出0，无Residual提示。租约负例补齐后全套2436 checks/0 failures（租约40、独占资源12）。独立只读审查限定范围无阻断；超时kill/reap有实现但尚未注入，CTest硬超时不保证收尾，消费者可执行仅作内部测试不对外分发。沙箱初始化Win32 5后经单次许可隔离外运行，未改权限。无需人工重复操作。失败记录FAIL文本和Probe目录，不自动递归删残留或改系统权限。
