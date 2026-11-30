# G1-03d-20 写入失败及租约／资源组合验证

用户已授权自行推进至确需人工测试/决定。本轮先补测试资源WriteState和确定性WriteProbe：PartialWrite实际只写5字节，FlushFailure写完整虚构字节但跳过flush并报告失败；这是测试注入，不是磁盘/系统故障。失败状态不可再写，资源仍有效且必须按已创建资源托管清理，不能用NoFileCreated捷径。

新增组合测试把纯内存CredentialLeaseManager与测试文件/槽串起来，未改真实执行或凭证代码。覆盖准备预留→prepared→borrow→settle→清理失败共同阻断→实际清理/目录确认后分别释放，以及准备写入失败已创建文件的OwnedResourcesRemain收束。没有真实消费者，静止输入为测试声明，不当成进程证明；外层手动同步两个协议，尚不是生产协调器。

本轮修改[测试资源](<../../../tests/OwnedFictionalFile.h>)、[托管测试](<../../../tests/FictionalResourceSlotTests.cpp>)、[组合测试](<../../../tests/CredentialResourceCompositionTests.cpp>)及CMake目标。测试目录禁用自动递归清理，不联网、不读取真实Cookie，不改ACL/权限。

助手VS x64 Debug构建成功，最终CTest16/16通过；托管51 checks/0 failures、组合68 checks/0 failures，两套各额外连续5次全部通过、退出0，无Residual提示。全套2418 checks/0 failures。写入注入及组合分别独立只读审查，无限定范围阻断；补原句柄GetFileSizeEx确认部分5字节/完整长度。命令沙箱初始化Win32 5后经单次许可隔离外执行，未改权限。无必须人工复验；可选VS x64-debug生成全部，启动项credential_resource_composition_tests或fictional_resource_slot_tests，Ctrl+F5（不附调试器，F5附加），预期0 failures/退出0。无需凭证/目录/断点/变量修改。失败反馈FAIL文本和目标，不自动递归删除残留。

仍未完成父链安全、真实工具文件替换兼容、全消费者静止证明、长寿命/崩溃托管，不能据此接真实凭证。
