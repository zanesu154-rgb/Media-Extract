> 历史快照：2026-12-01 基线统一前。原文中的当前、下一步和旧能力描述仅供追溯；现状以根 README、源码与现行路线为准。

# 当前开发路线

> 2026-11-11 建立。本文是规划，不是源码执行授权。当前检查点见[根 README](<../../../README.md>)，详细测试证据见[对应验证记录](<../../verification-index.md>)；长期工作规则见 [开发技能](<../../../skills/media-downloader-dev/SKILL.md>)；界面细节见 [现行 GUI 基准](<../../gui/visual-baseline.md>)。

## 1. 统一执行入口与当前检查点

**G1 已按指定 Debug 场景验收收尾（2026-11-18）。** 单视频与多链接共用串行工作区；既有播放列表仅保留当前开关及数量限制，不宣称逐视频支持。最后一组 [Cookie 字幕与日志 CL1～CL2](<../../verification/production-flow/g1-closeout-cookie-log.md>)全部通过，不重跑已通过的场景，也不扩大为全场景或 Release 验收。

**G2-01 已收尾：** [外部配置隔离](<../../verification/production-flow/g2-01-config-isolation.md>) Debug 自动验证及现场 A1/A2 均通过；未扩展登录来源。

**G2-02a 已收尾：** [手动清除门禁](<../../verification/production-flow/g2-02a-cookie-clear-guard.md>) B1–B3 全部通过，仅观察按钮，没有执行删除。

**G2-02b/c 已收尾：** [单次使用已导入 Cookie 解析](<../../verification/production-flow/g2-02bc-inspection-cookie.md>) 的受控进程、Debug 回归及现场 C1–C3 均通过。普通解析不继承，浏览器和网络配置尚未统一。

**G2-03 当前状态：** [精确格式保护](<../../verification/production-flow/g2-03-exact-cookie-context.md>) Debug 自动回归通过，现场 D1 通过，D2/D3 未测。留待用户原本就要刷新导入 Cookie 时补验，不为测试改变现有凭证，不自动读取凭证或试跑。

**G2-04a 已收尾：** [视频画质启动默认](<../../verification/production-flow/g2-04a-startup-quality.md>) Debug 自动回归及现场 E1/E2 均通过（2026-11-19），无失败或补充。

**G2-04b 已收尾：** [合并输出容器启动默认](<../../verification/production-flow/g2-04b-startup-container.md>) Debug 自动回归及现场 F1/F2 均通过（2026-11-19），无失败或补充。

**G2-04c 已收尾：** [下载类型启动默认](<../../verification/production-flow/g2-04c-startup-mode.md>) Debug 自动回归及现场 G1/G2 均通过（2026-11-19），无失败或补充。

**G2-04d 已收尾：** [字幕启动默认](<../../verification/production-flow/g2-04d-startup-subtitles.md>) Debug 自动回归及现场 H1/H2 均通过，无不通过项。只改字幕组持久化，不改字幕下载规则。

**G2-04e 已收尾：** [后处理启动默认](<../../verification/production-flow/g2-04e-startup-post-processing.md>) Debug 自动回归与现场 I1/I2 均通过（2026-11-19），无不通过项或补充。只改后处理组持久化，不改实际后处理。

**G2-04f 已收尾：** [播放列表／频道启动默认](<../../verification/production-flow/g2-04f-startup-playlist.md>) Debug 自动回归及现场 J1/J2 均通过（2026-11-19）。只调整设置作用域，不改列表执行规则。

**G2-04g 已收尾：** [FPS 当前解析筛选](<../../verification/production-flow/g2-04g-parsed-fps-filter.md>) Debug 自动回归及现场 K1/K2 均通过（2026-11-19）；用户补充已导入 Cookie 的解析入口下 FPS 表现一致。不新增 FPS 启动默认，不改 R08 批量 FPS。

**G2-05a 已收尾：** [共用 UTF-8 启动环境](<../../verification/production-flow/g2-05a-child-utf8-environment.md>) Debug 自动回归及普通解析中文标题现场 L1 均通过（2026-11-19）。认证与代理仍未统一。

**G2-05b 已收尾：** [登录来源提示](<../../verification/production-flow/g2-05b-login-source-hints.md>) Debug 自动回归及现场 M1/M2 均通过。只验收文案与布局，未改变认证行为。

**G2-05c 已收尾：** [代理环境继承说明](<../../verification/production-flow/g2-05c-proxy-environment.md>) Debug 自动回归及现场 N1 均通过（2026-11-19）。未新增代理设置，未验证实际路由。

**R20-a 已收尾：** [本地链接格式提示](<../../verification/production-flow/r20-a-local-link-format.md>) Debug 自动回归及现场 P1/P2 均通过（2026-11-19）。联网预检查尚未接入。

**R20-b 离线验证通过：** [单次预检查适配器](<../../verification/production-flow/r20-b-isolated-inspection.md>) 已验证请求归属、终态、取消和超时，未接主程序。

**R20-c 已收尾：** [手动单条联网检查](<../../verification/production-flow/r20-c-manual-single-check.md>) Debug 自动回归及现场 Q1/Q2 均通过（2026-11-19），不含批量或登录检查。

**R08 单视频 FPS 筛选漏项已收尾：** [修复记录](<../../verification/production-flow/r08-fps-category-filter.md>) 的 Debug 离线回归及原视频现场 Fps1/Fps2 均通过。不改推荐排序、批量规则或下载行为。

**R08 单视频自动推荐帧率分组已收尾：** [验收记录](<../../verification/production-flow/r08-fps-recommendation-groups.md>) 的 Debug 离线回归及原视频现场 Fps3/Fps4 均通过；手动档位不变。

**R08 当前解析的严格原声筛选：** [验证记录](<../../verification/production-flow/r08-original-audio-filter.md>) 的离线回归通过，Debug 现场 Aud1 通过（2026-11-19），Aud2 未测；有合适公开样例时可补验，不要求为此登录、改代理或更新工具。

**R08 当前解析的音频版本择优：** [验证记录](<../../verification/production-flow/r08-audio-version-ranking.md>) 的离线回归通过，Debug 现场 Aud3 通过（2026-11-19），Aud4 未测；遇到合适公开样例时可补验。

**R08 当前解析的音视频组合准入：** [验证记录](<../../verification/production-flow/r08-video-audio-admission.md>) 离线回归通过，Debug 现场 Av1 通过（2026-11-19），Av2 未测。用户另报 AcFun 样例的流类型未标注，但已有文件含音视频。

**R08 音轨未确认的手动兼容入口：** [验证记录](<../../verification/production-flow/r08-unknown-exact.md>) 离线回归及 Debug 现场 Ac1/Ac2 均通过；只验收手动入口和拒绝路径，不验收实际下载。

**R08 当前单视频编码推荐偏好已收尾：** [验证记录](<../../verification/production-flow/r08-video-codec-preference.md>)的 Debug 离线回归及现场 Vc1/Vc2 均通过；仅验收推荐、手选和提示，不包含实际下载或批量。

**R08 无登录来源的待执行音视频项逐链接选流已收尾：** [验证记录](<../../verification/production-flow/r08-batch-video-audio-selection.md>)的 Debug 离线回归及现场 Bs1/Bs2 均通过。登录来源、播放列表与其他模式仍走原流程。

**R08 已导入 Cookie 的批量逐链接选流已收尾：** [验证记录](<../../verification/production-flow/r08-batch-imported-cookie.md>)的 Debug 离线回归及现场 Bc1/Bc2 均通过；仅覆盖显式授权的 HTTPS 单视频音视频自动项。

**R08 统一单视频音视频自动选流已收尾：** [验证记录](<../../verification/production-flow/r08-unified-firefox-selection.md>)中 Debug 离线回归及现场 Fx1/Fx2 均通过；Firefox 指定样例产物为 4K。适用批次未获导入 Cookie 或 Firefox 授权时不启动；Chrome、Edge 旧流程不变。

**R08 待执行单视频「仅视频」统一选流已收尾：** [Debug 验证](<../../verification/production-flow/r08-unified-video-only.md>)的离线回归及现场 Vo1/Vo2 均通过。优先纯视频，无合格纯视频时保留符合画质上限的合一流及原音轨。

**R08 待执行单视频「仅音频」统一选流已收尾：** [验证记录](<../../verification/production-flow/r08-unified-audio-only.md>)的离线回归及现场 Ao1/Ao2 均通过；合一流提取未单独现场验证。

**R08 播放列表／频道批量范围提示已收尾：** [验证记录](<../../verification/production-flow/r08-playlist-batch-scope.md>)的 Debug 离线回归及隔离现场 Pl1/Pl2 均通过（2026-11-20）。只验收逐链接限额与计数提示，不含实际列表下载。

**R08 当前视频显示列表位置已按离线场景收尾：** [验证记录](<../../verification/production-flow/r08-playlist-position.md>)的 Pi1/Pi2 均通过。原列表位置只作展示，不作持久身份或总数；真实站点因无样例未测。

**R08 列表条目归属已按离线场景收尾：** [Pa1–Pa3](<../../verification/production-flow/r08-playlist-attribution.md>)按修订设置复验均通过。只验收专用样例，不代表生产逐视频选流或真实站点通过。

**R08 逐条目候选选流已按离线场景收尾：** [Ps1/Ps2](<../../verification/production-flow/r08-playlist-offline-selection.md>)均通过。每条只用自己的候选，空候选不沿用上一条 Format ID；未接入生产。

**R08 独立 yt-dlp 列表交互验证已完成：** [五种合成情形](<../../verification/production-flow/r08-playlist-interactive-probe.md>)通过；确认为逐项应答，实际空候选可能在候选帧之前失败。未接生产。

**R08 列表逐项选流会话离线验证通过：** 用户确认「条目失败停止当前列表，批次继续下一条输入链接」。[会话测试](<../../verification/production-flow/r08-playlist-selection-session.md>)覆盖应答配对、无候选帧失败及下一输入链接独立结算，未接入生产。

**R08 列表选流会话的离线 QProcess 验证通过：** [受控子进程测试](<../../verification/production-flow/r08-playlist-selection-process.md>)覆盖分段记录、退出排空、关闭输入后的写入拒绝与旧尝试隔离；未接正式下载引擎。

**R08 正式引擎离线列表交互已收尾：** [Pe1/Pe2](<../../verification/production-flow/r08-playlist-engine-debug.md>)均通过；仅覆盖专用 Debug 窗口、合成 URL 与受控工具。

**R08 正式引擎与独立工具合成对照通过：** [验证记录](<../../verification/production-flow/r08-playlist-standalone-engine.md>)覆盖逐项应答、次项无格式退出、失败后新尝试。不接真实站点或默认路径。

**R08 公开播放列表模拟选流已按指定样例验收：** [Rp1/Rp2](<../../verification/production-flow/r08-public-playlist-preview.md>)均通过。只覆盖拒绝联网及用户授权后匿名模拟前两项，未下载媒体，默认路径不变。

**R08 列表文件产出与部分失败已离线验证：** [本地传输探针](<../../verification/production-flow/r08-playlist-local-transfer.md>)确认两项产物各自匹配，次项无格式时首项文件保留、输入链接仍判失败。

**R08 公开播放列表实际下载已按指定场景验收：** [Rd1/Rd2](<../../verification/production-flow/r08-public-playlist-download.md>)均通过。仅覆盖独立 Debug 入口、匿名、纯视频、前两项和空目录；默认下载路径不变。

**R08 主窗口离线批次文件样例已收尾：** [Bt1/Bt2](<../../verification/production-flow/r08-offline-batch-transfer.md>) 用户界面验收均通过（2026-11-21）。仅覆盖合成文件归属、部分失败保留及继续下一条输入链接；默认下载路径不变。

**R08 主窗口公开列表批次下载已按指定场景验收：** [Pb1/Pb2](<../../verification/production-flow/r08-public-batch-transfer.md>) 修复后现场均通过（2026-11-21）；仅覆盖隔离 Debug 的授权取消与指定公开列表匿名纯视频产物及结算。

**R08 严格画质上限已按指定隔离场景验收：** [Pc1/Pc2](<../../verification/production-flow/r08-public-batch-height-cap.md>) 用户现场均通过；合一流回退与超限后续批以受控进程为证据，默认路径不变。

**R08 隔离公开批次的列表范围已按指定场景验收：** [Pr1/Pr2](<../../verification/production-flow/r08-public-batch-range.md>) 用户现场均通过（2026-11-21）；实际覆盖单视频与短列表混排。单项列表及「全部」仍以离线测试为证据。

**R08 隔离共用目录同名跳过已按指定场景验收：** [Pd1/Pd2](<../../verification/production-flow/r08-public-batch-shared-output.md>) 用户现场均通过；首次下载两项，复跑只跳过仍按链接成功结算。默认路径不变。

**R08 隔离未知残留保护已按指定场景验收：** [Pt1/Pt2](<../../verification/production-flow/r08-public-batch-residual-gate.md>) 用户现场均通过；关联的人工残留原样保留，当前链接失败，下一链接继续。可信续传尚未实现，默认路径不变。

**R08 续传来源离线对照已完成：** [同 ID 媒体换版对照](<../../verification/production-flow/r08-playlist-resume-identity.md>)确认：同 URL、视频 ID、Format ID 和总长度仍可能拼接异版；即使传 `If-Match`，服务忽略时 yt-dlp 仍可能成功。隔离门禁不变。

**R08 取舍已确认：** 用户选 A，可信续传独立安排，不作为本阶段逐条目自动选流接入的前置；保留已验收的同名跳过和未知残留保护。

**R08 常规批次接入核对已完成：** [边界矩阵和离线加固](<../../verification/production-flow/r08-playlist-normal-batch-readiness.md>)确认旧规则与逐条目严格上限有差异；隔离入口增加目录复核和引擎停止保护，常规路径不变。`--no-continue` 实测会用新下载替换残留，不能代替残留保护。

**R08 Debug 首页逐条目试用已按指定场景验收：** [Ph1/Ph2](<../../verification/production-flow/r08-home-batch-trial.md>)用户现场均通过（2026-11-22），覆盖取消确认、按批授权及专用目录实际产物。默认路径不变。

**R08 无覆盖提交离线对照完成：** [Windows 合成探针](<../../verification/production-flow/r08-playlist-no-overwrite-publish.md>) 12/12，确认单文件提交不覆盖、冲突及占用保留暂存、部分已提交不回滚；尚未接程序。

**R08 保存规则已确认：** 用户选 A：列表报错时，允许保存已完成且归属已核实的前序成品；当前链接仍判失败，批次继续。主动取消后不继续自动保存，不覆盖旧文件，不清理残留。

**R08 离线批次无覆盖保存已按指定样例验收：** [Pp1/Pp2](<../../verification/production-flow/r08-offline-batch-publish.md>)用户现场均通过（2026-11-22）；前序成品保存、失败后续批和同名副本保留符合预期，仅覆盖合成 Debug 样例。

**R08 首页实际产物名无覆盖保存试用已按指定场景收尾：** [Pn1/Pn2](<../../verification/production-flow/r08-home-batch-publish.md>)用户现场均通过（2026-11-22）；仅覆盖独立 Debug 入口的取消确认与指定匿名公开短列表的成品保存及同名跳过。未接日常目录、默认路径或 Release。

**R08 已有内容目录试用已按指定场景收尾：** [Px1/Px2](<../../verification/production-flow/r08-existing-directory-publish.md>)用户现场均通过（2026-11-22），仅覆盖隔离 Debug 目标的预置文件保留、跨批同名跳过和暂存保留。

**R08 首页按批可选逐条目选流已按隔离场景收尾：** [Pq1/Pq2](<../../verification/production-flow/r08-optional-home-publish.md>)用户现场均通过（2026-11-23）；未勾走原批量规则、勾选走本批独立目录、下一批不沿用授权。常规启动尚未接入。

**R08 常规 Debug 首页按批可选保存已按离线桌面场景收尾：** [Ra1/Ra2](<../../verification/production-flow/r08-regular-home-publish.md>)均通过（2026-11-23），其中 Ra2 在修正受控工具后复验通过。仅覆盖隔离配置与合成产物，不代表常规无参数启动的真实站点验收。

**R08 匿名「仅视频」逐条目安全保存子线已按指定样例收尾：** [Rf1/Rf2](<../../verification/production-flow/r08-regular-home-field.md>)用户现场均通过（2026-11-23）。仅覆盖独立匿名 Debug 入口的取消和指定公开短列表前两项的真实保存；不代表常规无参数启动、日常目录、默认规则或 Release 已验收。

**R08 离线短列表展开与勾选已按指定样例收尾：** [Re1/Re2](<../../verification/production-flow/r08-offline-playlist-expansion.md>)用户现场均通过。仅覆盖给定展开数据和勾选快照，不接常规首页、联网解析、下载或统计。

**R08 受控子进程交接已收尾：** [Rp3/Rp4](<../../verification/production-flow/r08-offline-playlist-expansion.md#L5-L10>)桌面均通过；仅覆盖独立 Debug 合成样例。

**R08 主程序隔离 Debug 首页离线展开已收尾：** [Rh1/Rh2](<../../verification/production-flow/r08-home-playlist-expansion.md#L15-L17>)桌面均通过；快照不入队，不联网，常规启动和 Release 不变。

**R08 B 站合集位置协议已按指定样例通过：** [Rd2](<../../verification/production-flow/r08-home-bilibili-collection.md#L28-L30>)通过，原合集展开 5 条；[Rb1/Rb2](<../../verification/production-flow/r08-home-bilibili-collection.md#L36-L38>)复验均通过，覆盖取消及真实条目勾选确认、不入队。YouTube Rm1/Rm2 未测。

**R08 离线执行候选预览已收尾：** [Rc1/Rc2](<../../verification/production-flow/r08-home-playlist-candidates.md#L13-L15>)桌面均通过，仅覆盖两份合成合集的快照交接和不入队。

**R08 候选串行模拟已收尾：** [Rs1/Rs2](<../../verification/production-flow/r08-home-candidate-simulation.md#L9-L11>)桌面均通过，仅覆盖合成候选与停止后不再派发。

**R08 隔离 Debug 候选下载接线已收尾：** [Rx1/Rx2](<../../verification/production-flow/r08-home-candidate-download.md#L10-L12>)桌面均通过。仅覆盖合成候选的派发、停止和同名保护。

**R08 隔离 Debug 公开合集勾选下载已按指定样例收尾：** [Ry1/Ry2](<../../verification/production-flow/r08-home-bilibili-selected-download.md>)均通过。新测试产物使用[集中目录](<../../build-and-test.md#r08-测试输出目录>)，日常目录和 Release 不变。

**R08 常规 Debug 首页合集离线试用已按指定场景收尾：** [桌面 Rz1/Rz2](<../../verification/production-flow/r08-regular-home-candidate-trial.md#L12-L14>)均通过；普通批次太快，运行中按钮置灰未观察到。

**R08 隔离 Debug 首页公开合集共存试用已按指定场景收尾：** [Rco1/Rco2](<../../verification/production-flow/r08-regular-home-public-candidate-trial.md#L13-L15>)均通过；运行中按钮置灰仅通过离线自动验证，现场未观察到。

**R08 无参数 Debug 首页合集勾选下载已按指定场景收尾：** [Rn1/Rn2](<../../verification/production-flow/r08-normal-home-public-candidate.md>)均通过；没有单列实际停止或真实登录的结果。用户补充的打开文件夹入口已接线。

**R08 已按约定范围收尾：** [独立发布候选 RC1/RC2](<../../verification/production-flow/r08-release-candidate.md#L11>)均通过，覆盖指定普通下载、公开合集勾选下载及打开文件夹。仅本地候选，不代表正式发行；日常 Release 不变。

**G4-01 已按指定范围收尾：** [G4-01a 普通批次现场验证](<../../verification/queue/g4-01-batch-result.md>)通过（2026-11-24）。只覆盖指定普通批次成功场景；路径报告不等于文件核验。

**G4-02 已按指定范围收尾：** [G4-02a 普通短列表现场验证](<../../verification/queue/g4-02-batch-path-reports.md>)通过（2026-11-24）；部分失败仅有受控证据。

**G4-03 已按指定范围收尾：** [G4-03a 普通批次本地路径核对](<../../verification/queue/g4-03-local-output-observation.md>)通过（2026-11-24）。仅核对结算时的文件属性，不证明归属。

**G4-04 已按指定范围收尾：** [G4-04a/b 会话内最近普通批次结果](<../../verification/queue/g4-04-recent-batch-result.md>)均通过（2026-11-24），覆盖只读查看、下一批替换与重启清空。

**G4-05 已按指定范围收尾：** [G4-05a/b 隔离 Debug 批次历史试用](<../../verification/queue/g4-05-batch-history-trial.md>)均通过（2026-11-25），覆盖首次写入、同一配置重启保留及会话结果清空。常规启动不接入。

**G4-06 已按指定范围收尾。** [G4-06a 常规 Debug 只读批次历史](<../../verification/queue/g4-06-regular-debug-batch-history.md>)双窗口刷新现场通过。正常读取误提示已修正并通过 Debug 回归。

**R07 按批选择匿名下载已按指定范围收尾。** [R07-A1](<../../verification/production-flow/r07-batch-anonymous-choice.md>)现场通过（2026-11-25）。

**G4-07 已按指定范围收尾。** [G4-07a](<../../verification/queue/g4-07-batch-history-details.md>) 的旧批次摘要、新批次详情和重启保留均通过（2026-11-25）。

**G4-08 已按指定范围收尾。** [G4-08a/b 批次历史开关与删除](<../../verification/queue/g4-08-batch-history-controls.md>)均通过（2026-11-25），覆盖开关持久化、暂停写入及取消和确认删除。

**G4-09 已按指定范围收尾。** [G4-09a 批内媒体查重预览](<../../verification/queue/g4-09-batch-archive-preview.md>)现场通过（2026-11-25），覆盖常规 Debug 的公开单视频重复输入场景。

**G4-10 已按指定范围收尾。** [G4-10a/b 跨批归档预览](<../../verification/queue/g4-10-cross-batch-archive-preview.md>)均通过（2026-11-25），覆盖常规 Debug 同目录重启后命中及不同目录不命中。

**G4-11 已按指定范围收尾。** [G4-11a 下载前归档提示](<../../verification/queue/g4-11-pre-download-archive-hint.md>)修正后现场复验通过（2026-11-25），结算跨批命中 1 个。首次漏提示的具体原因未确认。

**G4-12 已按指定范围收尾。** [G4-12a 历史请求对照](<../../verification/queue/g4-12-archive-request-evidence.md>)桌面通过；G4-12b 仅有离线证据，现场未测。记录的是请求摘要，不是成品检测，自动跳过暂缓。

**UI-01 已按指定范围收尾。** [UI-01a/b 主窗口左侧导航](<../../verification/workspace/ui-01-sidebar.md>)桌面均通过，覆盖切页、窗口缩放、暂存保留和独立日志。

**UI-02 已按指定范围收尾。** [UI-02a/b 首页工作区顺序](<../../verification/workspace/ui-02-home-workspace-order.md>)桌面均通过（2026-11-26），覆盖滚动、固定控制和暂存后取消批次确认。

**UI-03 已按指定范围收尾。** [UI-03a/b 首页项目工作区空间优化](<../../verification/workspace/ui-03-home-project-space.md>)桌面均通过（2026-11-26），覆盖常用按钮、取消确认及首页概览与任务页对照。

**UI-04 已按指定范围收尾。** [UI-04a/b 首页下载参数层级](<../../verification/workspace/ui-04-download-options.md>)桌面均通过，覆盖小窗口下的参数可达性、两区独立展开及折叠后值保留。

**UI-05 已按指定范围收尾。** [UI-05a/b 首页固定下载区](<../../verification/workspace/ui-05-fixed-download-controls.md>)桌面均通过，覆盖小窗口可读性和滚动时位置不变。未改变下载入口、取消语义或状态更新。

**UI-06 已按指定范围收尾。** [UI-06a/b 首页专业格式区](<../../verification/workspace/ui-06-professional-formats.md>)桌面均通过（2026-11-26），覆盖最小窗口布局、横向滚动和解析后折叠保留选择。未改变格式筛选、推荐、暂存或下载行为。

**UI-07 已按指定范围收尾。** [UI-07a/b 下载任务页布局](<../../verification/workspace/ui-07-download-task-layout.md>)桌面均通过（2026-11-26），覆盖最小窗口下最近批次结果入口与详情区的可达性。

**UI-08 已按指定范围收尾。** 最小窗口布局和刷新后的显示均通过桌面验收（2026-11-26）。[UI-08a/b 历史记录页布局](<../../verification/workspace/ui-08-history-layout.md>)

**UI-09 已按指定范围收尾。** [软件设置页布局](<../../verification/workspace/ui-09-settings-layout.md>)的 UI-09a/b 桌面均通过（2026-11-26），覆盖最小窗口下下载目录入口、Cookie 状态和页面分组。

**UI-10 已按指定范围收尾。** [UI-10a/b 运行日志自动换行](<../../verification/workspace/ui-10-runtime-log-wrap.md>)桌面均通过（2026-11-27），覆盖窄窗口折行及关闭重开后的状态保留。

**UI 阶段交接审计已完成。** [交接记录](<../../verification/workspace/ui-handoff-audit.md>)汇总 UI-01～UI-10 的指定范围和未覆盖边界；当前不再自动扩展视觉微调。

**UI-11 布局功能已验收。** [首页工作台](<../../verification/workspace/ui-11-home-workbench.md>)的宽窄排布及选择保留通过桌面验证；用户截图反馈实际观感与[首页视觉对照稿](<../gui-pre-unification/design/home-workbench-preview.html>)仍有明显差距，不视为整页视觉验收通过。

**UI-12 已按指定范围验收。** [首页首屏密度](<../../verification/workspace/ui-12-home-density.md>)的首屏和缩放两项均通过，截图中的视觉细节由 UI-13 跟进。

**UI-13 已按指定范围验收。** [首页视觉细节](<../../verification/workspace/ui-13-home-visual-details.md>)的侧栏焦点、折叠箭头和按钮样式均通过。

**UI-14 桌面布局验收通过。** 用户的补充反馈和修正记录见 [UI-14 首页工作台视觉对齐](<../../verification/workspace/ui-14-home-workbench-alignment.md>)。

**UI-14 补充修正已通过桌面复核。** 用户确认按钮文字、链接框高度、滚动区尾部和进度条的修正通过。

**UI-15 已通过桌面验收。** [UI-15a～c](<../../verification/workspace/ui-15-startup-default-settings.md>) 均通过。

**UI-16 已通过桌面验收。** [UI-16a/b](<../../verification/workspace/ui-16-home-session-directory.md>) 均通过。

**UI-17 已通过桌面验收。** [UI-17a/b](<../../verification/workspace/ui-17-runtime-log-clear.md>) 均通过。

**UI-18 已通过桌面验收。** [UI-18a/b](<../../verification/workspace/ui-18-runtime-log-export.md>) 均通过。

**UI-19 已通过桌面验收。** [UI-19a/b](<../../verification/workspace/ui-19-command-preview-allowlist.md>) 均通过。

**UI-20 已通过桌面验收。** [UI-20a/b](<../../verification/workspace/ui-20-runtime-log-level.md>) 均通过。

**UI-21 已通过桌面验收。** [UI-21a/b](<../../verification/workspace/ui-21-runtime-log-operation.md>) 均通过。

**UI-22 已通过桌面验收。** [UI-22a/b](<../../verification/workspace/ui-22-runtime-log-count.md>) 均通过。

**UI-23 已通过桌面验收。** [UI-23a/b](<../../verification/workspace/ui-23-runtime-log-reset-filters.md>) 均通过。

**UI-24 已通过桌面验收。** [UI-24a/b](<../../verification/workspace/ui-24-runtime-log-latest.md>) 均通过。

**UI-25 已通过桌面验收。** [UI-25a/b](<../../verification/workspace/ui-25-runtime-log-keyword.md>) 均通过。

**UI-26 已通过桌面验收。** [UI-26a/b](<../../verification/workspace/ui-26-runtime-log-follow.md>) 均通过。

**UI-27 已通过桌面验收。** [UI-27a/b](<../../verification/workspace/ui-27-runtime-log-empty-state.md>) 均通过。

**UI-28 已通过桌面验收。** [UI-28a/b](<../../verification/workspace/ui-28-runtime-log-export-scope.md>) 均通过。

**UI-29 已通过桌面验收。** [UI-29a/b](<../../verification/workspace/ui-29-runtime-log-export-confirmation.md>) 均通过。

**UI-30 已通过桌面验收。** [UI-30a/b](<../../verification/workspace/ui-30-runtime-log-export-location.md>) 均通过。

**UI-31 已通过桌面验收。** [UI-31a/b](<../../verification/workspace/ui-31-download-workbench.md>) 均通过。

**UI-32 已通过桌面验收。** [UI-32a/b](<../../verification/workspace/ui-32-download-task-status-filter.md>) 均通过。

**UI-33 已通过桌面复验。** 修复四列接线及卡片样式后，[UI-33a/b](<../../verification/workspace/ui-33-download-task-density.md>) 均通过。

**UI-34 已通过桌面验收。** 历史工具卡、批次记录卡及刷新反馈的 [UI-34a/b](<../../verification/workspace/ui-34-history-workbench.md>) 均通过。

**UI-35 已通过桌面验收。** 设置分组布局和滚动可达性的 [UI-35a/b](<../../verification/workspace/ui-35-settings-alignment.md>) 均通过。

**UI-36 已通过桌面验收。** 独立运行日志的最小窗口布局、筛选及关闭重开的 [UI-36a/b](<../../verification/workspace/ui-36-runtime-log-alignment.md>) 均通过。

**UI-37 已通过桌面验收。** 任务队列计数、空队列与筛选无匹配提示的 [UI-37a/b](<../../verification/workspace/ui-37-task-filter-feedback.md>) 均通过。

**UI-38 软件设置页内快速定位已被替代。** [旧布局](<../../verification/workspace/ui-38-settings-quick-jump.md>)构建与自动回归已通过，未单独桌面验收；UI-40 改为分类切换。

**UI-39 的整页视觉未通过。** [已实施样式统一](<../../verification/workspace/ui-39-unified-workbench.md>)，但用户实机截图显示首页与只读任务页仍分离，布局与效果图差距明显。

**当前 UI-40：任务优先的下载工作台。** `x64-debug` 构建与自动回归通过，用户确认 UI-40a～e 均通过，另报四项[实机补充反馈](<../../verification/workspace/ui-40-task-first-workbench.md#L17-L24>)，不记整页最终视觉通过。设置分类已替代 UI-38 的旧定位，不追记旧项通过。

**下一动作：复验 UI-40④。** [前次补充复验](<../../verification/workspace/ui-40-task-first-workbench.md#L26>)①～③通过、④不通过；用户授权按[下载任务目标图](<../../gui/full-vision-workbench.svg>)重建下载任务界面，明确排除直播。[新版验收记录](<../../verification/workspace/ui-40-task-first-workbench.md#按目标图重建下载任务页2026-11-30>)记录实现及同尺寸离屏证据。下一步逐区核对 Windows 实机渲染，仍按 1:1 标准，不把自动回归等同于整页视觉通过。

**前置与暂缓：** 最新完成事实见[根 README](<../../../README.md>)，详细证据查[验证索引](<../../verification-index.md>)。仍保留生产 M1；独立执行器/凭证租约不作为本步前置，不自动接入。R21 暂缓，若影响可达性、选项操作或执行数据则重评；R20 依赖共享解析上下文。用户于 2026-11-25 确认 B 站大会员已过期，后续现场验收使用无需大会员的样本，会员专属档位复验暂缓。

### G1 各步骤验收范围

| 编号 | 阶段目标 | 已落地与仍需继续的边界 |
|---|---|---|
| G1-01 | 格式筛选和推荐策略提取 | 指定场景收尾，F2-4 等边界见[记录](<../../verification/foundations/g1-01-test-plan.md>)。 |
| G1-02 | 公共下载配置提取 | 指定场景收尾；保留精确选择与自动规则的不同语义，[记录](<../../verification/foundations/g1-02-test-plan.md>)。 |
| G1-03 | 项目模型、串行控制、执行安全 | 单/批共享队列状态及当前请求绑定，主窗继续编排；独立执行器和凭证实验未接生产，见[生产门槛](<../../verification/credentials/g1-production-gates.md>)和[代码地图](<../../code-map.md>)。 |
| G1-04 | 多行输入、项目列表与所选详情 | G1-04w 指定离线现场通过；G1-04x 指定正式首页混批复验通过。暂存不等于通过预检或持久化。 |
| G1-05 | 有效导航、控制栏和折叠布局 | 专业格式/高级区折叠与首页固定操作区已分步验收；非最终导航或跨页全局控制。 |
| G1-06 | 独立只读日志窗口 | [指定场景收尾](<../../verification/workspace/g1-06-test-plan.md>)，含纵横滚动复验；不含输入、导出，容量淘汰仍有边界。 |

**G1 完成门槛：** 一项/多项使用同一项目与串行执行路径；列表与详情不串数据；控制区固定；已有下载、停止、Cookie 和日志指定回归通过；旧播放列表能力边界明确。默认值作用域、认证统一和逐视频列表展开可留给 G2/G3，界面不能提前承诺。

详细的旧队列与各轮检查点见[截至 2026-11-17 的路线快照](<../roadmap-history-through-2026-11-17/README.md>)。历史下一步不构成现在的执行授权。

### 每个源码小步骤的闭环

1. 助手给出当前编号、做什么/不做什么、涉及文件、保持不变的行为与验收项；取得对应授权。
2. 实施该小步骤并静态复查；能运行就构建/测试，失败先查原因，如实记录权限或环境限制，不虚构通过。
3. 交付一份编号一致的人工测试清单；等待反馈，不同时开展下个源码步骤。
4. 全部指定项通过才记录通过；未测留空。有失败先修同一编号；“其他补充”单独归类，不被通过项掩盖。
5. 同步 README 的结果和本文当前步骤，再提出下一候选。只更新受影响文档，不每轮重写所有规划。

每步开工先核对现有用户改动和可用版本管理/备份；未确认 Git 可用前不假定有提交点，不覆盖用户修改，不自动提交。采用可逆的小范围补丁；数据格式/设置迁移先明确兼容与恢复办法。交付至少说明修改位置、实际测试、未覆盖/已知风险和失败后如何返回，不靠删除媒体/凭证来“重置环境”。

目录变更仅随实际提取落位；旧文件纯搬迁另作小步骤，不与行为重写混合。源码步骤不强制每次先清理整个构建目录；普通增量构建即可，只有明确需要时再清理/重新配置。

## 按需查阅

本页维护唯一候选及 G1 门槛。下面是按需查阅的专题，不是平行开发队列。

- [GUI 实施原则与长期信息架构](<../../planning/gui-direction.md>)：近期开放哪些入口、长期如何分区
- [开发阶段与依赖](<../../planning/milestones.md>)：G0–G5 子里程碑及技术门槛
- [需求归并账（R01–R21）](<../../planning/requirements.md>)：需求状态、暂缓条件和证据入口
- [全量工作包（W01–W22）](<../../planning/work-packages.md>)：责任范围、依赖、优先级及验收边界
- [新需求与反馈归并](<../../planning/change-triage.md>)：处理规则、模板与既有决策
- [阶段交付与发布门槛](<../../planning/delivery.md>)：开发测试版、候选版、正式版的证据与授权边界
