# 用户反馈与统一改版回归约束

本页是改版检查索引，不替代原始反馈、[需求账](<../planning/requirements.md>)或[验证记录](<../verification/workspace/README.md>)。归档设计图不关闭问题，指定场景修复不扩大为全场景通过。

| 反馈或约束 | 集中改版的处理 |
|---|---|
| 两组主窗口看起来像两个程序 | 只用[现行五图](<visual-baseline.md>)；主窗口共用固定左栏、标题与内容起始线，历史不复用旧外壳。连续切页核对整体观感。 |
| [UI-11](<../verification/workspace/ui-11-home-workbench.md>)：首屏看不到待执行区、未解析卡空占位、参数不齐；[UI-12](<../verification/workspace/ui-12-home-density.md>)至[UI-14](<../verification/workspace/ui-14-home-workbench-alignment.md>)跟进焦点边框、箭头、按钮文字、链接框、进度条和底部留白 | 复核正常及最小窗口；保留键盘可见焦点、宽窄排布、可滚动详情和固定操作区，不退回首次交付的观感。 |
| [UI-16](<../verification/workspace/ui-16-home-session-directory.md>)：链接区下方留白、首页临时保存目录；[打开文件夹反馈](<../verification/production-flow/r08-normal-home-public-candidate.md#L14>) | 保留现有入口和本次目录／启动默认的区别；不能为缩减控件而取消打开文件夹。 |
| [R21](<../planning/requirements.md#L72-L74>)：开始待执行下载、移除所选、清空待执行后页面跳到当前输入项目 | 未定位、未修复。集中改版须复查这三条路径的焦点、滚动及操作可达性；若重现并影响操作或数据，先定位再交付，不把样式改动当作修复。 |
| [UI-33](<../verification/workspace/ui-33-download-task-density.md>)：首次实际只有两列 | 保留任务页四列表头、最小窗口可读性、状态筛选与所选详情映射；首页仍是紧凑概览。 |
| [日志重开和行首反馈](<../verification/workspace/g1-06-test-plan.md>) | 保留隐藏期间更新、重开露出行首、按用户的跟随／阅读状态定位和手动横滚。 |
| [UI-40 补充复验](<../verification/workspace/ui-40-task-first-workbench.md#L26>)：①～③通过，④不通过 | 保持专业格式展开时任务区高度稳定、设置分类字形完整、左栏分组对齐。下载任务页按[目标图](<full-vision-workbench.svg>) 1:1 逐区对照相同尺寸和状态，不把配色与结构接近记为通过。 |
| [UI-38](<../verification/workspace/ui-38-settings-quick-jump.md>) 已自动验证、未独立桌面验收 | UI-40 改为四组分类切换，继续核对草稿保留，不把旧布局记为通过。 |

下载等待、缩略图、选流与处理提示等真实使用问题继续按需求账原编号及原状态追踪（R15～R18 等），不因本轮归档或视觉改版关闭或改写结论。凭证、产物、停止与保存边界继续按原验证要求执行。
