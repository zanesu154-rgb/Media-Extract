# G1-03d-23 CRT/Python共享兼容核对

## 实际发现

[消费者测试](<../../../tests/FictionalConsumerSharingTests.cpp>)增加CRT r+b打开分支：父长期句柄有DELETE访问时，本机CRT返回EACCES。该errno本身不唯一识别底层错误，不等同于Win32精确共享冲突。

[独立Python探针](<../../../tests/python_file_sharing_probe.py>)使用固定虚构字节、Windows ctypes句柄，实际确认：

- 持有READ+DELETE且不共享DELETE时，普通Path.open('r+b')返回PermissionError/EACCES。
- 持有READ、不持DELETE但仍不共享DELETE时，普通Python读回/同内容写回/flush可成功。

由本次工具提供的Python解释器执行，8 checks/0 failures；没有使用系统yt-dlp或浏览器。无真实Cookie，正常固定测试目录，空目录非递归删除；第二路径清理需关旧句柄再打开DELETE句柄，只作为正常命名空间API对比，**不可直接用于生产安全删除**，未解决身份验证至重开竞态。

上游[yt-dlp cookies.py](https://raw.githubusercontent.com/yt-dlp/yt-dlp/master/yt_dlp/cookies.py)本次只读核对见YoutubeDLCookieJar.open使用普通Python open('r'/'w')，save经该入口写回；这是浮动master来源，不是本机打包工具精确版本证据，不执行/下载源码。可说明兼容性风险，不能推定所有版本全部Cookie阶段相同。

## 策略结论

不能把目前测试的持DELETE原句柄策略直接用于真实Cookie：它已与普通CRT/Python打开冲突。下一可自动研究项是“长期仅元数据/读取句柄固定身份、静止后安全取得删除句柄”的限定测试；若无法原子升级/防竞态则保守隔离，不能静默按路径重开删除。生产路径不改，现有M1行为不替换。

## 验证

消费者CRT分支18 checks/0 failures，额外五次通过；最终诊断标签区分CRT EACCES与Win32共享错误，构建成功/CTest17/17，全套2442 checks/0 failures。Python探针单独8 checks不计入CTest总数。独立CRT/消费者审查无限定范围阻断；Python探针独立审查限定范围无阻断；按审查将FILE_DISPOSITION_INFO改为精确单字节BOOLEAN结构，修正后再次8 checks/0通过。差异检查因目录非Git仓库失败，不算代码失败；依据逐项编辑记录和静态审查复核。命令沙箱初始化失败后单次许可隔离外运行，未改系统权限/ACL、无真实凭证访问。用户不需重复测试。
