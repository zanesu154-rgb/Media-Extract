# G1-03d-12 管理器唯一租约／代际准入协议

新增[声明](<../../../src/application/CredentialLeaseManager.h>)/[实现](<../../../src/application/CredentialLeaseManager.cpp>)、[测试](<../../../tests/CredentialLeaseManagerTests.cpp>)及CMake独立目标，不接主程序/引擎或Cookie文件。

每个管理器有UUID，接纳每个已准备租约时generation严格递增；所有修改需同时匹配manager/generation及租约当前session/item/attempt。相同项目尝试重新创建租约也获得新代际，旧回调不能影响新租约。仅管理器内部持有可修改租约，对外只有快照，不提供可绕过代际门禁的可变对象。

无租约或当前租约Released才能接纳下一已准备租约；Ready/InUse/待决定/CleanupPending/Quarantined均阻断。generation耗尽拒绝，不回绕。无效token构造或分配异常发生在替换旧记录/递增前。隔离原因分静止未知/归属未知，累积保留，拒绝未知枚举；当前仍不可恢复，清理成功布尔不能解除隔离。

## 重要范围

这里的准入仅指**管理器内已准备对象的接纳**，不是“允许先生成文件再询问”。canAdmit只是无副作用查询，不提供预留票据，未来文件准备必须先补原子准备预留/部分失败和残留管理，再生成任何明文。不是进程级singleton或跨管理器全局阻断；各manager独立，不提供跨实例安全。UUID非认证且非绝对无碰撞。

对象析构没有文件可删，也不持久化隔离记录；未来真实资源必须由长寿命管理器接管。来源安全、真实静止证据、文件创建/删除、重解析点、恢复及崩溃多实例仍未实现。

## 验证

助手VS x64 Debug增量构建成功，实际输出`CredentialLeaseManager: 31 checks, 0 failures`、退出0；CTest12/12通过，全套2254 checks/0 failures。沙箱初始化Win32 5后经单次许可隔离外运行，未改系统权限/执行策略；可选Vulkan头缺失未阻止构建，未安装组件。独立只读审查在本步范围无阻断，公共接口补清单线程/主动放弃保留/输入接受语义。代际耗尽仅静态检查，无强改内部变量注入；分配失败亦未注入。测试覆盖空管理器、无效token不改变状态、外管理器拒绝、每个非释放阶段阻断、清理失败不放行、同token新代际、全部旧代际修改拒绝、旧attempt拒绝、隔离原因累积/不可布尔解除和管理器独立。

仅使用虚构身份，无Cookie/路径/进程IO；全套中保留受控helper测试，不联网或读取凭证。

## 用户操作

无需重复助手已完成的自动验证。可选：VS x64-debug等配置结束，“生成→全部生成”，启动项credential_lease_manager_tests，Ctrl+F5，预期输出`CredentialLeaseManager: 31 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无需链接、目录、凭证、断点或改变量。不修改Windows权限/执行策略，不清理媒体或凭证。

失败停该项反馈目标、FAIL文本/退出码，不提供Cookie原文。

```text
M1. 管理器租约代际测试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选纯内存准备预留／部分失败收束协议，不创建真实文件、不接生产；本步不自动开工下一项。
