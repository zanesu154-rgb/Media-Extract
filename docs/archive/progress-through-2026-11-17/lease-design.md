# 凭证协议试验

[开发进度快照 · 2026-11-17](<README.md>) · G1-03d-10–15：契约、内存租约、归属与句柄探针

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

**G1-03d-15实施及测试记录：** 本轮G1-03d-15新增[Windows文件句柄探针](<../../../tests/WindowsFileHandleTests.cpp>)与CMake独立测试，仅固定虚构字节/普通本地测试目录，不接凭证/租约/引擎。验证CREATE_NEW不覆盖、完整写入读回、另一路径delete/rename精确共享冲突、兼容reader共享DELETE、原句柄标记删除及关闭后固定路径不存在/非递归移除空目录。禁用自动递归清理，无路径删除回退，异常保留报告；不证明父链抗替换或通用身份消失。助手VS x64 Debug构建成功、CTest13/13（2289 checks/0 failures），探针12/0另连续5次通过，无残留提示；独立审查无阻断，补共享错误码后最终复验通过。未改生产源码/GUI/Cookie/版本或系统权限，命令经单次许可隔离外运行。详见[本步说明](<../../verification/credentials/g1-03d-15-test-plan.md>)，无需用户重复；下一候选虚构内容独占资源封装/显式清理失败保留，父链/工具兼容/长期托管仍阻断生产，不自动接入。

**G1-03d-14设计记录：** 本轮G1-03d-14仅完成[文件归属与句柄清理设计](<../../verification/credentials/g1-03d-14-file-ownership-design.md>)：核对现有路径写零/递归清理与Microsoft CreateFileW/SetFileInformationByHandle文档，明确CREATE_NEW不覆盖、共享DELETE双向兼容、标记删除不等于对象消失；末端重解析检查不能证明父链安全。独立设计审查无阶段阻断，已补另一个打开者的共享拒绝预期、探针不自动递归清理及显式转交/预分配托管门槛。父链创建竞态、对象身份消失确认、真实工具替换兼容和长寿命残留托管仍阻断真实凭证接入；不读取Cookie/改权限/生产源码或构建。纯文档无新增运行证据，最近实际基线仍G1-03d-13构建成功/CTest12/12/2277 checks。用户无需操作；下一候选固定虚构内容的独立Windows句柄探针，不接租约/真实凭证，不自动开工。

**G1-03d-13实施及测试记录：** 本轮G1-03d-13扩展[管理器声明](<../../../src/application/CredentialLeaseManager.h>)/[实现](<../../../src/application/CredentialLeaseManager.cpp>)/[测试](<../../../tests/CredentialLeaseManagerTests.cpp>)，新增reserve/prepared/preparationFailed纯内存协议：先占代际名额再允许未来IO，preparing期间禁止借用/普通清理；成功一次提交，失败按无残留Released/自有残留CleanupPending/归属未知Quarantined收束，旧代际不能影响新预留，隔离中断提交。snapshot.preparing优先于底层Ready解释；admitPrepared仅留协议兼容，不供真实准备绕过预留。助手VS x64 Debug构建成功、管理器54/0、CTest12/12（2277 checks/0 failures），独立审查无阻断；声明不证明真实写入/删除，无文件或凭证IO/引擎接入。命令经单次许可隔离外执行，未改权限。未实现长寿命残留/准备执行器静止/跨manager协调，未注入分配失败；见[本步说明](<../../verification/credentials/g1-03d-13-test-plan.md>)，用户无需重复测试。下一候选文件归属与安全创建/删除策略设计，不读取真实凭证，不自动接生产。

**G1-03d-12实施及测试记录：** 本轮G1-03d-12新增[租约管理器](<../../../src/application/CredentialLeaseManager.h>)/[实现](<../../../src/application/CredentialLeaseManager.cpp>)及[测试](<../../../tests/CredentialLeaseManagerTests.cpp>)，独立CMake目标不接生产。manager UUID+递增generation包围原session/item/attempt校验，私有唯一lease，仅空或Released接纳下一已准备租约；旧代际/外manager/旧attempt拒绝，隔离原因累积且不可恢复。助手VS x64 Debug构建成功，新测试31/0、最终CTest12/12（全套2254 checks/0 failures），独立审查无阻断；已补单线程与返回语义。命令经单次许可隔离外运行，未改系统权限；未读凭证/文件或接引擎。canAdmit不是准备预留票据，不能据查询先创建明文；无全进程singleton/跨管理器阻断、残留持久化/静止证明，代际耗尽和分配失败未注入。详见[本步说明](<../../verification/credentials/g1-03d-12-test-plan.md>)，用户无需重复测试；下一候选纯内存准备预留/部分失败收束，不自动生产接入。

**G1-03d-11实施及测试记录：** 本轮G1-03d-11仅实施[纯内存租约协议](<../../../src/domain/CredentialLease.h>)/[实现](<../../../src/domain/CredentialLease.cpp>)及[离线测试](<../../../tests/CredentialLeaseTests.cpp>)，独立CMake目标不接主程序。模型从已准备Ready开始，单项目单借用，带session/item/attempt的静止声明控制保留/清理；新attempt严格递增、旧证据拒绝，清理失败维持Pending、隔离保守不可恢复，释放不可复用。无文件路径/Cookie/IO/进程观测，不能证明声明真实。助手VS x64 Debug构建成功、新测试36/0、CTest11/11（全套2223 checks/0 failures），独立审查无阻断；已补清布尔返回和主动放弃保留语义。命令经单次许可隔离外运行，未改系统权限。未实现准备/部分写入、租约实例代际/全局准入/隔离原因恢复/残留转交或真实凭证绑定，不宣称文件删除或全进程静止安全。详见[本步说明](<../../verification/credentials/g1-03d-11-test-plan.md>)，无需用户重复测试；下一候选管理器级唯一租约归属/准入及隔离原因协议，不自动接生产。

**G1-03d-10设计记录：** 本轮G1-03d-10仅完成[独立凭证生命周期契约设计](<../../verification/credentials/g1-03d-10-credential-contract.md>)，未实现租约或接生产。只读核对窗口准备/清理/停止继续/析构和独立owner，设计项目级租约、attempt借用、待决定保留、身份化静止交接、清理失败阻断及静止/归属未知隔离；关闭须保留退出证据通道，不能以isClosed证明可删。独立设计审查未见阶段阻断，已补恢复门禁并纠正现有目录在写入完成前交接窗口清理流程的事实。完整preflight、全消费者静止、长寿命残留转交、重解析点/浏览器/崩溃多实例仍是未实现门槛；不读取真实凭证/设置，不改生产源码/构建/GUI/版本/权限。纯文档无新增运行测试，最近实际基线仍为G1-03d-9构建成功/CTest10/10/2187 checks，不能当设计已实现。本步无需用户操作；下一候选为纯内存租约状态机+虚构身份离线测试，不创建Cookie文件、不接引擎，不自动开工。

