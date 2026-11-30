# G1-03d-18 测试专用单槽托管

新增[托管槽](<../../../tests/FictionalResourceSlot.h>)/[测试](<../../../tests/FictionalResourceSlotTests.cpp>)，扩展[虚构文件](<../../../tests/OwnedFictionalFile.h>)只读registration身份，CMake注册Windows目标；不改生产代码，不接租约/引擎或Cookie。

单线程固定容量单槽，UUID+generation票据，reserve关联资源registration且先于IO；beginCreation后不能取消预留。handoff接unique_ptr左值引用，校验当前票据/Creating/有效未标记资源/registration相同后无分配move；失败不消费。Held/CleanupBlocked阻断复用，清理失败保留同一对象句柄，成功到MarkedAndClosed仍等待外层消失声明，retire只在无活动句柄且外层确认时释放名额。旧代际/外槽不得操作。

测试在正常固定命名空间用READONLY造成局部清理失败，再转交槽；局部指针作用域结束后槽仍持原对象，再次失败保留，恢复属性后原对象重试成功。固定路径不存在及非递归空目录移除后才retire。目录autoRemove=false，失败只保留报告，不递归清理或路径删除回退。

## 限制

测试注册身份由调用方提供，不是认证或文件对象身份；不抵抗相同registration伪造、父链替换。创建失败无有效句柄、已标记但关闭失败不支持普通handoff，名额保守阻断；该异常未注入。托管者析构仅关闭句柄，不删除文件/持久记录；未验证直接析构保留分支，不是生产长寿命托管。对象内存分配与外部文件创建的完整异常安全尚未封装；生产需预分配并改两阶段创建。无真实静止证明、目录所有权或跨实例安全。

## 验证

助手VS x64 Debug构建成功，CTest15/15通过，全套2319 checks/0 failures；新测试实际输出`FictionalResourceSlot: 20 checks, 0 failures`，额外连续5次均通过、退出0，无Residual提示。独立只读审查在限定范围无阻断项，最终增量复核无新增生产链接。沙箱初始化Win32 5后经单次许可隔离外运行，未改系统权限/执行策略；可选Vulkan头缺失未阻止构建。空source/登记不匹配/已标记对象等负例仅静态核对，未运行验证。只使用虚构字节，不联网/读取凭证/更改ACL或系统权限。

## 用户操作

无需重复自动验证。可选VS x64-debug等配置完成，“生成→全部生成”；启动项fictional_resource_slot_tests，Ctrl+F5，预期`FictionalResourceSlot: 20 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无目录/凭证/断点/改变量要求。

Probe directory为正常提示；FAIL或Residual时反馈目标/文本/退出码，不自动递归删除，不修改系统权限。

```text
S1. 虚构资源单槽托管（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选测试资源创建前分配与两阶段创建协议收束，仍不接真实凭证或生产。
