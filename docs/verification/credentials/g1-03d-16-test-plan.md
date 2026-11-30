# G1-03d-16 测试用独占文件与清理失败重试

新增[测试封装](<../../../tests/OwnedFictionalFile.h>)/[测试](<../../../tests/OwnedFictionalFileTests.cpp>)及Windows CMake目标，不接生产、租约或真实凭证。封装不可复制/移动，CREATE_NEW持有原READ/WRITE/DELETE句柄，只写固定虚构内容；markAndClose删除标记失败时保留原句柄和错误，标记接受后关闭，重复成功幂等。析构只关句柄不路径删除，不负责长期残留持久化；不是生产凭证适配器。

## 失败测试选择

原本考虑外读者不共享删除，但原句柄已持DELETE访问会要求新打开者共享DELETE，无法以该简单场景构造阻挡。因此改为仅对本次测试文件设置READONLY属性，验证FileDispositionInfo失败/ERROR_ACCESS_DENIED且保留句柄、文件存在；恢复NORMAL属性后以同一原句柄重试成功。没有修改ACL或系统权限，属性改变只涉及虚构测试文件。测试设置/恢复属性仍按固定正常命名空间路径，不声称抵抗父链替换攻击。

QTemporaryDir自动递归清理关闭，提前报告测试目录，异常保留残留，不回退扫描/写零/路径删除；成功后仅确认固定路径不存在并RemoveDirectory空目录。若恢复属性失败，报告并保留，不强改权限或递归删除。

## 证据与限制

助手VS x64 Debug构建成功，CTest14/14通过，全套2299 checks/0 failures；新测试实际输出`OwnedFictionalFile: 10 checks, 0 failures`，额外连续5次通过、退出0，无Residual提示。独立审查在限定范围无阻断；lastError只记录最近显式清理错误，不覆盖创建/写入失败，未经清理直接析构保留文件分支仅静态核对未正向运行。沙箱初始化Win32 5后经单次许可隔离外执行，未改系统权限/执行策略；可选Vulkan头缺失未阻止构建。固定路径消失仅为测试命名空间证据，不是通用对象消失证明。创建失败/短写/刷新失败、CloseHandle失败注入、析构后的残留托管/重试、父链稳定、外工具兼容及崩溃恢复仍未验证。

## 用户操作

助手完成可安全执行的构建和全部回归，无必须重复的人工测试。可选VS x64-debug等配置完成，“生成→全部生成”；启动项owned_fictional_file_tests，Ctrl+F5，预期`OwnedFictionalFile: 10 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无需链接、凭证、断点或改变量。

Probe directory是正常诊断，成功后应有空目录删除断言通过；Residual或FAIL时反馈目标/文本/退出码（路径可脱敏），不要手动递归删除或改系统权限，不索取真实Cookie。

```text
O1. 虚构资源清理重试（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选测试用资源转交与残留记录生命周期设计，不自动推广到真实凭证。
