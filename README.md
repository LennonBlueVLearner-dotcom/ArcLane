# 朱廊试剑 · ArcLane

两个可分别迁入 UE5 游戏的 C++ 运行时插件和一个可操作的第三人称训练场。**ArcSight** 负责在柱子、矮墙、墙角和移动门附近调整相机。**ArcEdge** 负责在两次姿态采样之间检测刀刃与移动受击体的接触。

[离线对照页](Results/index.html) · [13 秒对比演示](Results/Comparison.mp4) · [接入现有角色](Docs/Integration.md) · [实测与限制](Docs/Validation.md) · [算法](Docs/Method.md) · [选题和相关工作](Docs/Research.md)

![UE5 训练场](Results/Frames/court.png)

**最值得先看的结果**　60 Hz 立柱折返时，原生弹簧臂最大一步移动 195.85 cm，ArcSight 为 14.52 cm。在另外 24 个未参与调参的合成场景中，单步超过 50 cm 的次数从 648 减到 82，仍有 3 次切镜。15 Hz 薄目标测试里，逐帧法、九点直线扫掠和 ArcEdge 分别检出 25、253、363 个应命中的位置。转身和折返动作仍需保留中途姿态。[实验条件与反例](Docs/Validation.md)

## 从源码启动训练场

在 Windows x64 上安装 UE 5.9、匹配的 MSVC 和 Windows SDK。将仓库克隆或解压到短英文路径，用 PowerShell 7 在 [ArcLane.uproject](ArcLane.uproject) 所在目录运行以下命令。若引擎安装在自定义位置，两条命令都加上 `-Engine "D:\UE_5.9\Engine"` 并替换为实际路径。

```powershell
pwsh -NoProfile -File ./Tools/Lab.ps1 -Mode Build
pwsh -NoProfile -File ./Tools/Lab.ps1 -Mode Play
```

训练场由 [游戏模块](Source/ArcLane) 在启动时生成。演示为单机训练，无网络对战、音频或第三方美术资源。

**建议路线**　按 2 等角色靠近立柱，然后按 C 切换镜头。按 3 看同一刀扫过三名守卫，再按 B 重放另一种判定。按 1 回到自由训练。窗口获得焦点后操作。[查看带操作提示的起始画面](Results/Frames/controls.png)

| 键鼠 | 效果 |
|---|---|
| 1 | 自由训练。正面有木偶，右前方有移动木偶，持盾木偶会格挡。 |
| W A S D、鼠标或方向键 | 移动、调整视角 |
| 鼠标左键或 F、空格 | 挥刀、闪避。按住鼠标左键可连续挥刀。 |
| Tab 或鼠标右键 | 锁定或解除目标 |
| 2 / 4 / 5 / 6 / 7 | 立柱折返、移动门、横穿立柱、矮墙、快速转向 |
| 3 | 15 Hz 采样的挥刀演示，五倍慢放，地上三条线是采样时的刀向 |
| C | 原生弹簧臂与 ArcSight 互切。左上角显示臂长。 |
| B | 切换实际命中反馈并重放。右上角同时给出两种算法当刀的命中数。 |
| R / H / Esc | 重置场景、显示或隐藏信息、退出独立程序 |

Free Training 中守卫是可反复击打的训练木偶。棕色盾牌会截断 ArcEdge 判定，击中时木偶后仰并出现火花。逐帧对照只检查当前刀段与身体，不处理掩体和盾牌。比较采样算法时请用 3 号场景，那里没有格挡和墙体干扰。

## 用在自己的项目里

关闭目标项目的编辑器，从 [Plugins](Plugins) 复制需要的插件目录到目标项目的 `Plugins`。在目标工程中启用插件，编译 Development Editor 后再打开。两个组件都能从蓝图调用。要同时试用两份蓝图，请先启用两个插件，然后复制 [Content/ArcLaneExamples](Content/ArcLaneExamples) 并保留相对路径。已有同名文件时先检查差异。[打包与启动验证](Docs/Validation.md)记录了纯蓝图项目的测试条件。

| 插件 | 最短接法 | 需要由游戏提供 |
|---|---|---|
| [ArcSight](Plugins/ArcSight) | 在本地角色上添加 Arc Sight Component，将已有 Camera 和胸口参考点交给 **Follow Camera**。自定义镜头栈可直接调用 **Solve View**。 | 观察点、相机输入、正确的 Camera 通道和近距离回退。 |
| [ArcEdge](Plugins/ArcEdge) | 给刀根和刀尖加标记，攻击有效窗依次调用 **Begin Marker Swing → Advance Marker Swing → End Swing**，遍历返回的命中结果。 | 候选受击胶囊、动作采样时序、伤害与联网规则。 |

**可编辑蓝图**　在内容浏览器的 [ArcLaneExamples](Content/ArcLaneExamples) 里，角色 BP_ArcSightCharacter 的 Connect View 展示镜头接线。武器 BP_ArcBlade 的 Open Window、Sample Window 和 Close Window 可以从攻击事件中直接调用。[迁移和调用步骤](Docs/Integration.md)写明了候选目标、每次采样的时间和接触输出。

只使用插件时，无需复制工程材质、Procedural Mesh、GameMode、HUD 或配置。详细示例、同一刀去重、盾牌截断、遮挡通道和异常处理见[接入手册](Docs/Integration.md)。

## 复现实验

使用本机验证的 **UE 5.9.0，CL 61469031，Windows x64**。建议把源码解到短英文路径，使用 PowerShell 7。默认查找用户目录和 Program Files 下的 Epic Games/UE_5.9。可加 `-Engine "D:\UE_5.9\Engine"`。需要能编译该版本 UE 的 MSVC 和 Windows SDK。

```powershell
pwsh -File Tools/Lab.ps1 -Mode Build
pwsh -File Tools/Lab.ps1 -Mode Blueprints
pwsh -File Tools/Lab.ps1 -Mode Play
pwsh -File Tools/Lab.ps1 -Mode Test
python -B Tools/report.py
python -B Tools/verify.py Saved/ArcLane/Test
pwsh -File Tools/Lab.ps1 -Mode Shots
pwsh -File Tools/Lab.ps1 -Mode Shots -Native
pwsh -File Tools/Lab.ps1 -Mode Package
```

完成 Build 后，可在 UE 5.9 中打开 [ArcLane.uproject](ArcLane.uproject)。若指定了 `-Work`，打开该工作目录下的 `Lab/ArcLane.uproject`。

已随附 [M_Ink](Content/ArcLane/M_Ink.uasset)。编辑器里打开 Entry 是空关卡，按 Play 后运行时生成场景。只有需要重建缺失材质时才执行 `-Mode Material`。它使用 UE 的 PythonScriptPlugin 创建双面、无光照、顶点色材质，会保留已存在的同名资产。

本机路径含中文时，可给每条脚本命令都附上 `-Work D:\ArcLaneWork`，使用独立英文目录。脚本将源文件复制到 Work 下的 Lab，输出测试数据到 `Lab/Saved/ArcLane/Test`，打包版本到 `Pack/Windows`。指定 Work 应使用本项目专属目录，已有同名文件会被同步覆盖。源码中删除或重命名了类时请换空目录，脚本不会主动删除旧文件。编译使用外部 AutoSDK 时让 `UE_SDKS_ROOT` 指向现有的 SDK，或准备 `Work/SDK/HostWin64`。若不传 Work，则使用工程原目录，DDC 和打包输出在 .work 下。

**仅复核存档**可以直接执行下面的命令。Python 脚本只依赖标准库。Node 脚本验证离线交互、文件链接和数据切换。

```powershell
python -B Tools/verify.py Results/Tests Results/Packaged
python -B Tools/report.py Results/Tests
python -B Tools/studies.py
python -B Tools/repeat.py
python -B Tools/gallery.py
node Tools/check_gallery.js
```

**复测耗时**　默认的 `Tools/repeat.py` 会从 [七次计时](Results/Timing/timings.csv) 重算分位数。若使用默认目录完成 Package，可用 `python -B Tools/repeat.py --capture .work/Timing --exe .work/Pack/Windows/ArcLane.exe` 串行启动七次游戏，将原始数据和总表放到新目录。自定义 Work 时请调整 `--exe` 路径。该脚本校验重复运行时所有非计时字段一致。

**复现录像**　完成 Package 后，在同一个 Work 下依次运行 `-Mode PackTest`、`-Mode PackShots`、`-Mode PackShots -Native`、`-Mode PackRecord`、`-Mode PackRecord -Native`。可用 `python -B Tools/reel.py <Pack/Windows/ArcLane/Saved/ArcLane>` 合成双机位录像。需要 FFmpeg 的 libass、libx264 和支持中文的字体，可加 `--ffmpeg` 指定可执行文件。编辑器下对应 Shots、Record、Test。移动特性预览为 `-Mode Mobile`，会写入编辑器的 Shots 目录。

### 重新生成可选交付件

普通接入不需要下面的创作工具。Tools/ArcKit 是单独的编辑器工程。重建蓝图时，Examples.ps1 需传 `-SourcePlugins` 从运行时插件源码构建，省略时需要预先生成插件压缩包。它只把生成结果放进独立 Work 中，已有的 Content/ArcLaneExamples 不会被覆盖。默认 All 模式也运行额外的变帧率镜头和折返挥刀实验。单独复测时在相同的 Work、插件来源下使用 `-Mode Stress`，结果在 KitSrc/Saved/Studies（源码插件）或 Kit/Saved/Studies（预编译包作为输入）。将这个目录传给 Tools/studies.py 可重新计算统计。

```powershell
pwsh -File Tools/Examples.ps1 -Work D:\ArcLaneWork -SourcePlugins
pwsh -File Tools/BinaryPlugins.ps1 -Name ArcSight -Work D:\ArcLaneWork
pwsh -File Tools/BinaryPlugins.ps1 -Name ArcEdge -Work D:\ArcLaneWork
```

每次 BinaryPlugins.ps1 产生独立的 PluginBuilds 子目录。把两份带时间戳的目录传给 `python -B Tools/binary_release.py <目录一> <目录二>`，生成预编译插件包。该脚本默认检查本机 BuildId。最后可用 `pwsh -File Tools/ProbeExamples.ps1 -Work D:\ArcLaneWork` 在两个空工程中分别加载随附蓝图和预编译插件。还可用以下命令制作一份含蓝图的合并包并验证跨项目迁入。测试会创建独立项目，不会给现有工程改配置。上述 PowerShell 工具均接受指向引擎 Engine 目录的 `-Engine` 参数。

```powershell
python -B Tools/bundle.py
pwsh -File Tools/DropTest.ps1 -Work D:\ArcLaneWork
```

`DropTest.ps1 -EditorOnly` 会在生成临时关卡并执行编辑器游戏模式的实际调用后停止。默认还会用本机 C++ 工具链构建 Win64 Development 包，再运行同样的蓝图调用。可用 `python -B Tools/drop_report.py <生成的带时间戳目录>` 复核输出，写入 Results/Build/Drop.txt。复核归档使用 `python -B Tools/check_delivery.py`。本机生成全部归档时，先运行制作预编译插件与蓝图包的命令，再运行 `python -B Tools/release.py` 和 `python -B Tools/check_delivery.py --archives`。后者还需要已放在 Win64 下的游戏，生成的 SHA256SUMS.txt 包含各压缩包、视频和游戏文件。

## 读结果前

镜头测试的位移单位是厘米，测的是相邻帧相机世界坐标。镜头在封闭空间仍会收臂，自动换位会改变取景。近战假定刀刃沿短弧运动，无法从两帧恢复整圈转身或中途折返。测试基于脚本动作与预设碰撞代理，生产项目应使用自己的动画、地图和目标机验证。

## 许可

本项目的原创代码、文档和示例采用 [MIT + NO CLAUDE 1.0](LICENSE)（`LicenseRef-MITNC-1.0`）。再分发时请保留版权声明和许可全文，遵守第 2 条对 Anthropic 等主体的限制。Unreal Engine、引擎资源和第三方内容仍受各自的许可条款约束。
