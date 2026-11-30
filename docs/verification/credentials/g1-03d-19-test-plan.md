# G1-03d-19 测试资源两阶段创建与失败收束

扩展[虚构文件](<../../../tests/OwnedFictionalFile.h>)/[托管槽](<../../../tests/FictionalResourceSlot.h>)/[测试](<../../../tests/FictionalResourceSlotTests.cpp>)。无生产/CMake改动，不接凭证。新registration构造不IO，create仅一次；slot测试在文件IO前完成unique_ptr分配，原路径构造保留供旧探针兼容，不表示所有调用者已迁移两阶段。

CREATE_NEW失败返回无句柄时记录创建失败及错误，新增handoffCreationFailure左值交接到NoFileCreated。只接受当前票据/Creating/登记标签匹配/实际创建失败且无句柄的对象；普通handoff仍拒绝无句柄。NoFileCreated禁止清理碰撞路径，仍需外层“本次自有义务均完成”声明才能retire；不要求碰撞文件消失，因该文件不属于此次失败创建。目录等义务必须由外层明确收束，不能据无文件句柄认定没有任何残留。

测试用另一槽碰撞本次原owner已创建的文件，确认FILE_EXISTS/ALREADY_EXISTS、失败对象可交接、retryCleanup拒绝、retire不触碰原owner；后续原owner继续READONLY失败→托管→恢复属性→清理，验证碰撞未夺取或删除原资源。固定正常命名空间，不是抗父链替换/真实对象认证；registration可由调用方伪造。

## 证据与限制

助手VS x64 Debug构建成功，CTest15/15通过，全套2328 checks/0 failures；托管测试实际输出`FictionalResourceSlot: 29 checks, 0 failures`，额外连续5次通过、退出0，无Residual提示。独立只读审查在限定范围无阻断；最终增量复核完成。碰撞测试只独立断言原owner句柄有效和可继续清理，未新增原字节读回，不声称本用例单独验证内容完整性；失败创建错误保存在对象内，槽cleanupError不能当创建错误。沙箱初始化Win32 5后经单次许可隔离外执行，未改系统权限/执行策略。仅固定虚构内容，临时目录自动递归清理关闭，只移除空目录；不联网或读取真实凭证。短写/刷新失败、已标记但CloseHandle失败、无句柄但外部目录残留、分配失败注入、析构后长寿命托管和崩溃恢复仍不在本步验证范围。

## 用户操作

无需重复助手自动验证。可选VS x64-debug等配置完成，“生成→全部生成”，启动项fictional_resource_slot_tests，Ctrl+F5，预期`FictionalResourceSlot: 29 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加，无凭证/目录/断点/改变量要求。Probe directory为正常诊断；FAIL/Residual时反馈目标、文本/退出码，不递归删残留、不改系统权限。

```text
T1. 两阶段创建失败收束（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选测试资源写入失败与已创建对象的显式状态收束，不直接接真实凭证。
