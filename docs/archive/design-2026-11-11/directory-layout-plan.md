# 目录梳理与渐进迁移建议

> 历史报告：[档案导航](<../README.md>)。结构、行号及发现以当时为准；查现行接线请用[代码地图](<../../code-map.md>)。

> 2026-11-11；配套架构与 GUI 整合的目录规划。本轮未移动、重命名或删除文件，未修改源码/构建/发布脚本，未运行构建或打包。依据文件清单及脚本静态检查；清单不显示空目录，未取得 git 跟踪状态，因此不声称缓存已被提交或不存在空目录。

## 1. 当前结构

```text
项目根目录/
├─ CMakeLists.txt / CMakePresets.json   构建入口
├─ YtdlpGuiRelease_2.0.cpp / .h         主窗口、业务编排；main 也在 cpp 中
├─ core/                              解析/下载引擎、日志脱敏和高亮
├─ resources/fonts/                   字体与 OFL 许可
├─ docs/                              路线、审查、测试及历史文档
├─ skills/media-downloader-dev/        项目协作规范
├─ installer/                         Inno Setup 配置、第三方说明
├─ package-portable.ps1                便携包脚本
├─ build-installer.ps1                 安装包脚本
├─ README.md                          当前进度入口
├─ GUI界面整合草案.md                  GUI 目标方案
├─ ytdlpREADME.md                      本地外部工具参考
├─ .vs/                               Visual Studio 本机状态/索引
└─ out/build/x64-debug/                CMake/Ninja/Qt 生成物及编译输出
```

本次文件清单未发现 .gitignore 或 dist 下的文件；不能据此认定项目是否由 Git 管理、缓存是否已入库、dist 是否为空目录。脚本设计的发布输出是 dist/MediaDownloader 和 dist 下的安装包。

## 2. 问题与保留项

- 根目录源码与脚本、参考文档混放；规模尚小，不应为了整洁立即搬全项目。
- core 的语义过宽：引擎、通用脱敏和依赖 Qt GUI 的 LogHighlighter 放在一起。未来按职责分，而不是继续把所有新代码塞入 core。
- .vs 和 out 是本地状态/生成产物，不是主程序源码；不要阅读自动生成的 moc/cmake 文件来代替源文件审查，也不要手工改生成文件。
- resources/fonts、installer、docs、skills 的归属基本清晰，保留。字体及许可不能拆散；项目技能不是应用运行资源，不应随便复制进发行包。
- 当前没有独立测试源码目录；随第一项纯逻辑提取建立 tests，不先建空测试工程。
- 文件名中的 Release_2.0 是现有标识，不是当前版本。暂不连同 target、EXE、设置身份、安装 AppId 一并重命名。

## 3. 建议目标结构

以下为规划，新增文件仅在实际提取对应职责时建立，不一次创建全部空目录。

```text
项目根目录/
├─ CMakeLists.txt
├─ CMakePresets.json
├─ README.md
├─ src/
│  ├─ main.cpp
│  ├─ ui/                       主窗口、下载页、设置页、详情及日志窗口
│  ├─ application/              串行控制器、请求编排
│  ├─ domain/                   项目/结果数据、格式策略、设置值类型
│  ├─ infrastructure/
│  │  ├─ ytdlp/                 现有解析/下载引擎、进程协议适配
│  │  ├─ settings/              QSettings 存储与兼容迁移
│  │  └─ credentials/           DPAPI 与临时凭证生命周期
│  └─ logging/                  脱敏/事件/有界缓冲；可视高亮留在 ui
├─ tests/                       离线单元测试与无真实秘密的样例
├─ resources/fonts/             保持现有资源根位置
├─ docs/
│  ├─ development-roadmap.md
│  ├─ architecture-review-2026-11-11.md
│  ├─ directory-layout-plan.md
│  ├─ gui/                      后续迁入 GUI 草案/状态交互文档
│  ├─ testing/                  后续归并验收文档
│  ├─ reference/                后续放外部工具参考（标明来源/版本）
│  └─ archive/                  后续放历史存档
├─ scripts/                     后续迁入构建/便携/安装脚本
├─ installer/                   现有配置与第三方许可说明
├─ skills/                      项目协作规范
├─ out/                         本机构建输出，不作为源码交付
└─ dist/                        可再生成的发行暂存/包，不存放用户媒体
```

目录名表示依赖方向：ui 发出意图并展示数据，application 编排任务，domain 不读取 QWidget/QSettings/QProcess；infrastructure 对接外部工具和存储。logging 不反向依赖主窗口。Qt Core 值类型可以继续使用，不为了“纯净分层”另造字符串和事件系统。

## 4. 迁移顺序：与 GUI 同步，不另开大搬家

本节仅为迁移依赖建议，不是另一份实施队列；当前步骤以[开发主线 §1](<../../development-roadmap.md#1-统一执行入口与当前检查点>)为准。用户随后明确仅执行 x64 Debug 清理，没有迁移源码目录；清理后的生成文件变化不记为目录重构。

1. **先记清规则，保持现有文件位置。** 架构第一小步提取格式策略时，直接建立 src/domain 和对应 tests；CMake 显式列出新文件，旧代码逐步调用它。
2. **新 GUI 组件放 src/ui。** 项目模型/串行控制器随 G1 放到明确归属；不把主窗口简单剪成数个同名 cpp 后当成解耦完成。
3. **旧引擎纯搬迁作为独立机械步骤。** 从 core 迁入 src/infrastructure/ytdlp 时，同步 CMake、include、AUTOMOC 输入及文档链接；当轮不夹带进程行为重写。脱敏迁入 logging，高亮迁入 ui。
4. **拆 main 和迁主窗口再单独验收。** 保留应用名称、组织名、设置路径、APP_VERSION、target/EXE 名和安装 AppId。主窗口是否改名另议，不作为必要条件。
5. **文档和脚本最后集中整理。** GUI 草案、参考及存档迁移需更新相对链接；脚本迁入 scripts 必须同时修正根路径计算和调用关系。可在根目录保留兼容入口，避免旧命令立即失效。

每一轮移动后验证 CMake 配置/编译、启动字体、必要下载回归；脚本变更另做便携包/安装验收。无法构建时不能声称迁移已通过。物理搬迁与行为修改分开，便于定位回归和恢复。

## 5. 已确认的路径耦合与安全边界

- [CMake 源码列表](<../../../CMakeLists.txt#L98-L121>)显式引用现有根源码/core 路径；移动必须更新。
- [字体复制](<../../../CMakeLists.txt#L60-L92>)与[便携脚本](<../../../package-portable.ps1#L151-L165>)均依赖根目录 resources/fonts，暂不搬资源。
- [构建预设](<../../../CMakePresets.json#L5-L13>)使用 out/build；[便携脚本](<../../../package-portable.ps1#L86-L89>)也查找该路径，保持一致，不随目录美化更换。
- [便携脚本](<../../../package-portable.ps1#L70-L71>)及[安装构建脚本](<../../../build-installer.ps1#L56-L57>)把自身目录当项目根；直接移动到 scripts 会改变资源、CMake、输出等解析位置。
- [安装脚本调用关系](<../../../build-installer.ps1#L92-L108>)要求两个 ps1 相邻，并相对根定位 installer/setup.iss。Inno 配置以自身位置读取 [THIRD-PARTY-NOTICES](<../../../installer/setup.iss#L68>)；不能只移动配置而漏掉许可。
- [便携输出清理](<../../../package-portable.ps1#L126-L142>)接受 OutDir 后递归删除已有目标，尚未见强制限定在专属输出子目录的校验。默认路径不等于任意参数都安全；后续发布加固应校验规范化绝对路径、危险目标和归属，未经确认不得用 -Force 清理。此次不运行脚本。

.vs 可重建但含本机工作状态；out 可重建但可能含待分析日志或现成构建；dist 即使是输出目录也可能被手工放入其他文件。**可忽略提交不等于可以立即删除。** 本轮均不清理。

后续如建立 Git 忽略规则，优先精确限定根 .vs/、out/、dist/；先核实跟踪状态。避免通配忽略所有 exe/dll/txt，误隐藏需管理的依赖、许可或样例；忽略规则也不会自动取消已有跟踪。

## 6. 不混淆四种目录

1. **源码目录**：开发文件与资源。
2. **构建目录**：生成 EXE、moc、缓存及资源副本。
3. **发行/安装目录**：主程序、同级 yt-dlp/FFmpeg/FFprobe、Qt 运行库和字体。
4. **用户数据/下载目录**：设置、已保存凭证、临时凭证及用户媒体；凭证路径不得为了源码整理而迁移。

便携包目前是程序目录可复制，不代表设置和凭证全部保存在程序目录。不要新增仓库 cookies/、downloads/ 或自动落盘 logs/ 来制造“整齐”的假象。发布工具仍优先位于主程序 EXE 同级；不因源码出现 infrastructure/ytdlp 就把运行工具改到那里。
