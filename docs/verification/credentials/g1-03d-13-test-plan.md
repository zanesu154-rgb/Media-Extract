# G1-03d-13 纯内存准备预留与部分失败收束

扩展[管理器声明](<../../../src/application/CredentialLeaseManager.h>)/[实现](<../../../src/application/CredentialLeaseManager.cpp>)/[测试](<../../../tests/CredentialLeaseManagerTests.cpp>)，不改主程序、CMake、引擎、Cookie或版本。

reserve在管理器可接纳时校验身份、分配代际并独占名额；从此禁止第二份接纳/预留。snapshot.preparing=true期间底层state暂为Ready，但不能借用/结算/普通清理；调用者必须优先解释preparing，不能将Ready当执行许可。prepared匹配当前handle+token后关闭预留并成为可借用Ready，重复/过时代际结果拒绝。旧admitPrepared保留为协议兼容入口，不允许真实文件实现用它绕过预留；真实适配器尚未接入。

preparationFailed结果必须明确：

- NoResourcesRemain：调用方确认无任何自有残留，Released，允许下一代预留；不是“创建失败所以默认没残留”。
- OwnedResourcesRemain：自有部分资源仍存在且归属安全已知，CleanupPending；清理失败继续阻断，只有完整删除确认后释放。
- OwnershipUnknown：归属不明，Quarantined并记录原因，不允许清理布尔解除。

准备期间可隔离，中断预留，后续prepared/失败回调不再提交。未知枚举/错身份/外manager/旧代际不改变当前对象。reserve在任何外部文件IO之前调用；本模型只验证协议，不证明调用者声明真实。准备异常/未回调时保守保留名额，析构仍无文件/持久化，真实适配器未来须长寿命持有并报告失败。

## 验证与边界

助手VS x64 Debug增量构建成功，实际输出`CredentialLeaseManager: 54 checks, 0 failures`、退出0；CTest12/12通过，全套2277 checks/0 failures。独立只读审查在限定范围无阻断项；最终增量逐项复核。沙箱初始化Win32 5后经单次许可隔离外运行，未修改Windows权限或执行策略。prepared/失败结果为调用方声明，返回真只表示协议接受，不证明真实写入或删除成功。测试覆盖预留占用、执行和清理门禁、完成/失败一次提交、三种失败收束、错token/旧代际、隔离中断和清理重试。无凭证或路径，不做文件IO，不接消费者静止观察。未做分配异常/代际耗尽注入，不代表真实文件所有权/重解析点/崩溃恢复已完成。

## 用户操作

助手先完成自动构建及全套回归，无需用户重复。可选VS x64-debug等配置完成，“生成→全部生成”，启动项credential_lease_manager_tests，Ctrl+F5，预期输出`CredentialLeaseManager: 54 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无断点/改变量/链接/目录/凭证要求。不改权限或执行策略，不删媒体或凭证。

失败反馈目标、FAIL文本及退出码，不索取真实Cookie。

```text
R1. 准备预留测试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选准备文件归属与安全创建/删除策略的设计核对（不读取真实凭证）；不把协议通过直接当作允许创建真实Cookie文件或生产接入。
