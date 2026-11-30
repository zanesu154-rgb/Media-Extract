# G1-03d-15 独立Windows句柄探针

新增[探针](<../../../tests/WindowsFileHandleTests.cpp>)与CMake Windows独立测试目标，未改生产代码，不接租约/引擎或真实Cookie。

固定虚构字节写入本次QTemporaryDir内唯一登记文件；立即禁用自动递归清理。CREATE_NEW、不继承句柄、持有READ/WRITE/DELETE但仅共享READ/WRITE；检查正常非目录非重解析对象、完整写入/flush、重复新建不覆盖字节。另一个路径删除/重命名应失败，显式共享既有DELETE访问的读取句柄可打开。关闭读者后，原DELETE句柄调用FileDispositionInfo标记删除并关闭，在固定正常测试命名空间下查询原路径不存在，仅RemoveDirectory空目录。不回退路径删除/写零/扫描/递归删除；失败残留保留并报告测试目录。

这是正常测试目录中单一对象的API语义探针，不是父链抗替换/TOCTOU/恶意同用户防御证明；路径消失不是通用对象身份消失证明，不向真实manager声明清理完成。没做重解析点/改名攻击注入、外工具写回兼容、复杂文件系统、关停残留托管或崩溃恢复。持有DELETE权限对其他打开者共享模式的要求不能省略。

## 助手证据

助手VS x64 Debug构建成功，最终CTest13/13通过，全套2289 checks/0 failures；探针实际输出`WindowsFileHandle: 12 checks, 0 failures`，额外连续5次通过、退出0。独立审查在限定范围无阻断；已补删除/重命名必须返回ERROR_SHARING_VIOLATION，最终重新构建/全套/五次重复均通过，无残留提示。句柄守卫未复制；失败诊断的通用GetLastError仅供参考，非API布尔/字节比较不保证对应错误码。沙箱初始化Win32 5后经单次许可隔离外运行，未改系统权限/执行策略；可选Vulkan头缺失未阻止构建。只处理虚构测试文件，不读凭证、不联网、不改ACL/系统权限。

## 用户操作

无需重复自动测试，不要求调整权限或提供文件。可选复验：VS配置x64-debug，等配置完成，“生成→全部生成”；启动项windows_file_handle_tests，Ctrl+F5，预期`WindowsFileHandle: 12 checks, 0 failures`、退出0。Ctrl+F5不附加调试器，F5附加；无需链接/目录/凭证/断点/改变量。

失败停该项，反馈FAIL文本/退出码；如出现Residual test directory，仅反馈测试残留提示（可脱敏），不要自动递归删除或改系统权限。

```text
H1. Windows句柄探针（可选）：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

下一候选为虚构内容的独占文件资源封装与显式清理失败保留，不直接接真实凭证；父链稳定/外工具兼容和长寿命残留托管仍是生产门槛。
