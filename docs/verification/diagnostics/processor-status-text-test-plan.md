# R18 处理步骤提示修正

用户在G1-03f-1验收补充：勾选封面和元数据，下载前先出现“后处理步骤已结束，正在完成文件处理”。源码确认任意MD_POSTPROCESS finished均使用该文案，不能证明已进入最终收尾；实际现场处理器名称/执行阶段未收集，不断言具体预处理器或工具顺序错误。

本步在[下载引擎](<../../../core/YtDlpDownloadEngine.cpp>)共用[提示映射](<../../../src/infrastructure/ytdlp/ProcessorStatusText.h>)：started/processing泛称“正在执行处理步骤”，Merger原合并提示保留；finished显示“当前处理步骤已结束，等待后续下载或处理...”。不再推断最终收尾，不靠延时隐藏。仅改文案，PostProcessing枚举与任务成功/失败判定保持，不宣称生命周期分类已细分。无下载参数/Cookie/停止/调度/版本改动。

新增[离线映射测试](<../../../tests/ProcessorStatusTextTests.cpp>)，覆盖五类处理器的start/processing/finished、合并大小写、未知状态；只验证提示函数，不是真实yt-dlp hook端到端测试。独立只读审查在本步文案范围未发现阻断性编译或行为问题，核对函数、引擎调用、测试和CMake注册；此为静态结论。助手未执行构建/CTest（既有命令环境受阻，用户同意代验证），运行结果待反馈。

## 验收结果（2026-11-15）

用户确认P1全部构建通过、P3封面元数据启动提示及最终产物通过，无不通过项；最初P2留空并请求助手执行。助手随后实际执行完整CTest：25/25通过、退出0、6.10秒；ProcessorStatusText为34 checks/0 failures，全套逐目标合计33931 checks/0 failures。P2已由助手补齐，不再未测，不记为用户运行。原沙箱执行仍在初始化时报Win32 5、命令未运行，经本次单次批准对同一CTest命令隔离外执行成功；未运行权限修复，未改Windows权限/执行策略、未联网下载或读真实凭证。offscreen字体/raise提示未造成测试失败，不证明全部原生窗口行为。

R18按指定场景验收通过并收尾；仅文案映射修正，不宣称完整处理阶段生命周期已细分。此轮只运行测试及同步证据，无源码修改，无需用户重复P2。

## 原用户验证（保留追溯）

1. P1：VS选择x64-debug，关闭旧程序，等待CMake重新配置后“生成→全部生成”。失败反馈第一条错误，勿运行旧程序。
2. P2：普通PowerShell在项目目录执行以下命令，不需管理员、不改执行策略：

```powershell
# 请先在 PowerShell 中进入项目根目录，再执行以下命令。
& 'C:\Program Files\Microsoft Visual Studio\18\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe' --test-dir 'out/build/x64-debug' -V
$LASTEXITCODE
```

预期25/25通过、退出0，出现ProcessorStatusText的0 failures。若只有24项，先检查是否完成全部构建/重新配置，不当新测试已执行。命令只运行本地离线测试及日志，不下载真实媒体/读真实凭证。

3. P3：启动项YtdlpGuiRelease_2.0，Ctrl+F5（F5附调试器，无需断点）。使用此前复现的授权视频，新输出子目录；勾选视频封面和元数据后下载。预期下载前若出现处理步骤事件，应为中性提示，不再“正在完成文件处理”；后续视频流、合并及最终完成正常，输出可播放。验证一项单视频与一批两链接即可，无需重跑之前完整停止/Cookie矩阵。不要求每个样例都出现hook提示；若没有出现记下现象，不强行制造事件。不要删除媒体/凭证或重导Cookie。

失败停对应项，反馈编号/脱敏现象，不提供Cookie/Token。若需回退：引擎新增include删除；started/processing原Merger判断保留、其他提示原“正在进行后处理：”+processor；finished原“后处理步骤已结束，正在完成文件处理...”——该原文案已知误导，回退仅排查非推荐恢复。CMake新增processor_status_text_tests块可移除再重新构建；不删除用户媒体。尚未为本修复生成独立全文件备份，不声称有新备份。

```text
P1. 全部构建：通过 / 不通过
P2. CTest：通过 / 不通过
提示测试输出、CTest汇总和退出码：
P3. 封面元数据启动提示及最终产物：通过 / 不通过
未测子项：
不通过项说明（编号＋现象）：
其他补充：
```

在本修复人工验收点暂停后续源码。
