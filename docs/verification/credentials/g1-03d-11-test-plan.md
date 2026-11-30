# G1-03d-11 纯内存凭证租约协议

新增[声明](<../../../src/domain/CredentialLease.h>)/[实现](<../../../src/domain/CredentialLease.cpp>)、[测试](<../../../tests/CredentialLeaseTests.cpp>)与独立CMake目标。未链接主程序，不含Cookie/文件路径/读写/删除/进程观测。

## 本步最小边界

模型从Ready开始，表示一个已经准备且归属已确认的租约；本步不实现Empty/Preparing/部分写入，也不创建真实租约。单项目串行单借用，Token包含session/item/attempt；构造拒绝空身份，借用后InUse，带身份的全消费者静止声明才允许进入RetainedForDecision或CleanupPending。停止请求不需要单独事件，保持InUse；待决定不能凭重复旧证据清理，必须显式requestCleanup放弃项目保留。新借用只能来自待决定保留，session/item不变、attempt严格加一，计数耗尽不回绕。

CleanupPending拒绝借用；cleanupResult(false)表示清理失败已记录并继续阻断，返回true指“输入接受”不是清理成功；只有allOwnedResourcesGone=true进入Released。Released不可重新借用。所有输入要求当前身份；旧attempt不能清理/释放新借用。Quarantined保守不可恢复，重复隔离幂等；不能用一个“成功”布尔清除归属或静止疑虑。原因细分和恢复、全管理器新准备阻断、长寿命残留交接仍未实现。

Quiescence仅为调用方对当前借用的所有消费者静止声明，不验证真实性；单借用整体代表该attempt的消费者集合，不单独登记子进程。未来进程证明、租约实例身份与执行绑定必须另步设计，不直接接受任意外部回调作为证据。无秘密内容也不代表凭证安全功能已完成。

## 验证

助手VS x64 Debug增量构建成功，新测试实际输出`CredentialLease: 36 checks, 0 failures`、退出0；CTest11/11通过，全套合计2223 checks/0 failures。独立只读审查在限定范围内无阻断，已在公共声明补清requestCleanup主动放弃保留及cleanupResult返回接受而非成功的语义。命令沙箱初始化Win32 5后经单次许可隔离外运行，未改系统权限/执行策略；可选Vulkan头缺失未阻止构建，未安装组件。覆盖空身份/跨会话/错项目/错attempt、重复借用、使用中禁止清理、待决定保留、新attempt交接、旧证据拒绝、清理失败重试、释放幂等、隔离阻断和计数耗尽。

## 用户操作

助手先完成构建及全套回归，无需用户重复。可选复验：VS配置x64-debug，等CMake配置结束，“生成→全部生成”；启动项credential_lease_tests，Ctrl+F5，预期输出`CredentialLease: 36 checks, 0 failures`、退出0。不需链接/目录/凭证，不改变量/权限。Ctrl+F5不附加调试器，F5附加。

失败停该项，反馈目标、FAIL文本/退出码，不提供Cookie/Token原文，不删媒体/凭证或清理目录。

```text
L1. 纯内存租约测试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选优先补管理器级唯一租约归属/全局准备准入与隔离原因协议；不自动创建真实凭证文件或接入生产。
