# 开发文档导航

新会话先读[接手入口](<../AGENTS.md>)与[当前状态](<../README.md>)，再按任务选一条。无需预读历史、测试全集或整套 yt-dlp 参考。

| 现在要做什么 | 从这里读 |
|---|---|
| 确定下一步、准备开工 | [唯一队列与 G1 门槛](<development-roadmap.md>)；涉及源代码先读[开发协作规则](<../skills/media-downloader-dev/SKILL.md>) |
| 查需求或暂缓问题 | [需求账 R01–R21](<planning/requirements.md>)；查依赖再开[工作包 W01–W22](<planning/work-packages.md>) |
| 找真实接线、函数或测试入口 | [代码地图](<code-map.md>) → 对应源码、CMake 或测试 |
| 构建、跑回归、核对历史验收 | [Debug 构建与验证](<build-and-test.md>) → [按主题定位验证记录](<verification-index.md>) |
| 核对真实按钮、设计新界面 | [GUI 导航](<gui/README.md>) → 选当前控件、视觉稿或近期草案 |
| 获取 Release、维护 GitHub 构建与发布 | [自动发布说明](<release.md>) → [本轮交付验证](<verification/production-flow/github-release-baseline.md>) |
| 查 yt-dlp 选项语义 | [yt-dlp 参数速查](<reference/yt-dlp/README.md>) → 选一个分册，并核实实际工具版本 |
| 查早期方案、旧结果、旧目录 | [历史档案](<archive/README.md>)，只在需要追溯时打开 |

## 历史与第三方资料

- [历史档案](<archive/README.md>)不能作为当前构建命令、权限、测试覆盖或“下一步”的依据。
- 发行合规查[第三方声明](<../installer/THIRD-PARTY-NOTICES.txt>)和[字体 OFL](<../resources/fonts/OFL.txt>)；这些文件的存在不代表发行包已验证齐全。

## 最小维护流程

1. **一个事实写到一个地方。** 当前检查点在[根 README](<../README.md>)；唯一下一候选在[路线](<development-roadmap.md>)；R 编号归[需求账](<planning/requirements.md>)，W 编号归[工作包](<planning/work-packages.md>)。
2. **记录和操作分开。** 构建命令放[构建页](<build-and-test.md>)；步骤、结果及未覆盖写对应验证页，区分助手自动、用户现场和静态核对。新增记录放到匹配主题目录，加一条索引，不向入口粘贴整段过程。
3. **摘要先给结论和边界，再链接证据。** 摘要只放大多数任务需要的内容。入口以约 50 行内为目标；正文接近约 150 行或 15 KiB 时考虑按主题拆分，第三方/历史分册按完整章节或代码块拆，不截断证据。
4. **改完检查。** 路径与书签要可解析；先核对源码／CMake再判断现状；不把旧结果写成新测试，不把视觉认可当源码授权。归档只存历史快照，不保留另一套滚动进度。

`out/` 是构建产物和旧备份、`.vs/` 是 IDE 状态；都不是接手资料。不清理、不复制其中内容到文档，也不读取运行数据或凭证。
