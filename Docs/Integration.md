# 把 ArcSight 或 ArcEdge 接进已有游戏

两个插件彼此独立。每个插件只引用 Core、CoreUObject、Engine、PhysicsCore。程序网格、训练场、HUD、按键、脚本和材质全在示例工程中。测试版本为 UE 5.9.0 Win64。其他引擎版本需要重新编译和验证。

## 安装

**同时迁入两份示例**　按下方源码安装步骤启用并编译 [ArcSight](../Plugins/ArcSight) 和 [ArcEdge](../Plugins/ArcEdge)。关闭编辑器，再把 [ArcLaneExamples](../Content/ArcLaneExamples) 放进目标工程的 Content，重新打开项目。保留原项目的输入映射、GameMode、相机设置和关卡。若有同名文件，先检查差异。也可以只安装需要的插件，略过示例。

**自行生成预编译版**　参考 [构建脚本](../README.md#重新生成可选交付件)。预编译插件要与目标引擎构建匹配，并保留 Binaries、Source 和 Intermediate，后者含预编译清单和对象文件。示例的[独立项目打包与运行验证](../Results/Build/Drop.txt)使用 UE 5.9.0 Win64、Editor BuildId 61469031。其他构建请从源码重新编译。

**纯蓝图游戏打包**　请确认使用的插件在游戏项目的 `.uproject` 里显式启用。发行包的 .uplugin 设置为 `EnabledByDefault=false`。没有项目 Source 目录时，UE 仍需为原生插件生成临时目标。首次打包请允许构建编辑器和游戏两个目标，并备齐匹配的 MSVC 和 Windows SDK。检查打包日志中是否生成了项目自己的可执行文件。如果只看到引擎通用的 UnrealGame.exe，应运行一下打包结果并确认模块能加载。已经有正式游戏目标的 C++ 项目沿用项目原来的构建方法。

**源码版**

1. 关闭编辑器，按需复制目录，得到 `项目/Plugins/ArcSight/ArcSight.uplugin` 或 `项目/Plugins/ArcEdge/ArcEdge.uplugin`。若从本机开发目录复制源码到其他引擎构建，只复制对应的 .uplugin 和 Source，不带 Binaries 和 Intermediate。若工程中已有同名目录，先比较变更。
2. 用插件管理器启用，或将所需项合入已有的 `.uproject` 的 Plugins 数组。不要用示例的配置覆盖原项目。需要可编译的 C++ 项目和对应版本的编译工具链。蓝图项目可以先添加一个空 C++ 类。
3. 若从 C++ 调用，在模块的 Build.cs 依赖中加入使用到的插件名。构建 Development Editor 后再打开项目。无需引入训练场、Python 或第三方素材。

```json
[
  { "Name": "ArcSight", "Enabled": true },
  { "Name": "ArcEdge", "Enabled": true }
]
```

## 两份可直接打开的蓝图

在 UE 5.9 内容浏览器中进入 **Content → ArcLaneExamples**。先启用所需插件并重启，再从这里迁移所需资产。也可以在编辑器关闭时把所需的 .uasset 复制到目标工程同名相对路径下。两份示例互相独立，可以只装一个。较旧的引擎通常不能直接读取较新的 .uasset。

### BP_ArcSightCharacter

打开[角色示例](../Content/ArcLaneExamples/BP_ArcSightCharacter.uasset)，从 **My Blueprint → Functions → Connect View** 查看具体连线。父类是 Character。LookPivot 在胶囊中心上方 27 cm，GameCamera 和 LookPivot 都挂在胶囊上。Event Graph 中 BeginPlay 只为已有本地控制权的角色启动 Connect View。若角色晚于 BeginPlay 被玩家接管，请在游戏获得本地控制权的事件中调用 Connect View，再检查 Connected。返回成功只表示已绑定。要读取 Follow View，请等到第一次 Post Physics 更新完成，刚绑定时读取的是初始值。切到其他摄像机或失去控制时调用 Disconnect View。

沿用自己的第三人称角色时，可保留原有角色、模型、移动和 Enhanced Input。按示例添加 Sight 和 LookPivot，把 GameCamera 引用换成现有相机。注意断开旧的弹簧臂驱动，关闭该相机的 Use Pawn Control Rotation。空白示例本身不绑定键位，也不会抢占 Player 0。

### BP_ArcBlade

[武器示例](../Content/ArcLaneExamples/BP_ArcBlade.uasset)是一个无可见网格、无自动 Tick 的 Actor。把它作为 Child Actor Component 挂到现有武器的有效刀根 Socket，或生成后附着到武器。默认刀尖在本地 +X 方向 120 cm，按模型调整 BladeRoot 朝向与 BladeTip。保持武器世界缩放一致，Blade Radius 单位为世界厘米。

| 时刻 | 调用 | 游戏侧处理 |
|---|---|---|
| 进入攻击窗 | Open Window，传 Candidates | 先过滤己方和持刀者。Started 为假时不要继续。 |
| 姿态更新后 | Sample Window，传 Candidates 和 Step Seconds | 遍历 Contacts，拆出 Target、Point、Normal 和 Seconds In Swing。在游戏侧检查阵营、无敌帧、伤害和反馈。 |
| 离开攻击窗 | 采样最后姿态，再调 Close Window | 中断、换武器和传送也应关闭。 |

Candidates 是胶囊组件引用数组，Step Seconds 是两次采样间经过的秒数。不要让每个受击者各调用一次 Sample Window，整组目标应当同时传入。示例中的组件所有者是武器 Actor。若角色自身的胶囊会阻挡掩体射线，要在 Edge 的 Ignore Cover 中加入持刀角色，或改用只检测场景的通道。要实现按时序格挡，使用下文的自定义代理路径。

训练场用 C++ 驱动相同插件，便于记录数据和切换对照。示例蓝图可直接给现有游戏接线，不依赖训练场代码和材质。[蓝图加载和调用记录](../Results/Build/Blueprints.txt)包含独立进程里的实际检查结果。

## ArcSight · 现有第三人称角色

### 方式一　让组件驱动 Camera

在本地控制的角色上添加 **Arc Sight Component**。新建一个 Scene Component 作为胸口或肩部的观察点，另建一个 Camera Component。两者可同为角色根节点的子组件。观察点不要挂到相机下。典型 180 cm 角色可以从脚底上方 115 cm 试起，胶囊中心作为根时要减掉胶囊半高。Camera 的 Use Pawn Control Rotation 关闭，保证只有这台游戏相机处于激活状态。移除原弹簧臂对这台相机的驱动。

在本地玩家获得控制时，执行 **Follow Camera**，传 Camera、Pivot Component。Use View Rotation 开启时用所属 Pawn 的 ViewRotation，关闭时用参考点的世界旋转。控制器仍由游戏处理鼠标和摇杆。节点会返回是否建立绑定。成功后在 Post Physics 更新，**Follow View** 给出最近结果。**Focus Target** 和 **Target Offset** 是可选的目标与世界空间偏移，仅影响机位评分，不会接管锁定和转向。

角色失去本地控制或切换镜头时调用 **Stop Following**，组件停止写入 Transform。再次绑定会清空历史。死亡、传送、回放跳转和硬切后也可单独调用 **Reset View**。不要在已自动绑定的同一实例上每帧再调用 Solve View。

### 方式二　接入已有相机栈

每个本地视角持有独立实例。在运动完成后，每帧调用一次 **Solve View**，五项主要输入是世界观察点、期望相机朝向、观察点速度 cm/s、帧间秒数、可选关注目标。输出是世界坐标和朝向。C++ 简例假定 Sight、Camera、Pivot 和 Desired 已由调用者提供。

```cpp
#include "ArcSightComponent.h"
#include "Camera/CameraComponent.h"

const FArcSightView Frame = Sight->SolveView(Pivot, Desired, GetVelocity(), DeltaSeconds);
if (!Frame.bUnsafe)
{
    Camera->SetWorldLocationAndRotation(Frame.Location, Frame.Rotation);
}
```

- **遮挡通道**默认 Camera，探球半径 16 cm，臂长 430 cm。使用简单碰撞。需要阻挡镜头的墙、门、柱要对这个通道 Block。持有者、FocusTarget 与 IgnoreActors 跳过。附着武器若是独立 Actor，要显式忽略。被忽略的目标不能同时充当遮挡墙。
- **取景**默认围绕 Pivot 转动。Max Yaw、Max Lift 限制自动偏航与抬升，Anticipation 默认 0.30 s，Return Cm Per Second 默认 430。精确瞄准建议关掉 bReframe 并将 MaxYaw、MaxLift 设为 0，或切回游戏自有 ADS 镜头。射击方向、准星和武器命中检测要用同一套瞄准规则。
- **失败信号**观察点本身与阻挡体重叠、输入无效时，bUnsafe 为真。自动绑定会保留上次变换，游戏可改用头部机位、隐藏角色局部或修正参考点。bCut 表示首次求解、重置、远距离跳转、超时或无法验证帧间连续路线，应重置后续相机平滑。首帧 bCut 是预期行为。
- **查询边界**球扫约束的是眼点与观察点之间的空间。宽视场、分屏、超宽屏或较大近裁剪面都可能导致画面边缘穿帮。可按近裁剪面的半对角线试调半径。焦点遮挡只检测目标上的一个点，不保证整个人都入镜。相机碰撞之后叠加震动仍需复检。

## ArcEdge · 从一把剑开始

### 蓝图接法

1. 在攻击者上添加 **Arc Edge Component**。在武器组件下放 BaseMarker 和 TipMarker 两个 Scene Component，分别对准有效刀刃起止位置，或挂在对应 Socket 下。设置 Blade Radius，例如 3 cm。目标方准备胶囊组件。它们作为几何代理使用，读取时不要求开启碰撞。
2. 用游戏已有的敌我筛选、战斗注册表或较宽的邻域查询提供候选胶囊数组。覆盖武器在两次采样之间扫过的区域和可能冲入的目标。若只把当前帧与刀刃重叠的敌人传入，会丢掉跨帧目标。
3. 在攻击有效窗开始时调用 **Begin Marker Swing**，传入两个标记和胶囊数组。只有当刀柄也随稳定转轴公转时才传 Orbit Pivot，例如训练场的胸前点。默认留空会让刀根直线移动、刀身方向沿短弧转动。两个标记不可重合。
4. 在动画和运动完成后调用 **Advance Marker Swing**，给出当前数组和距离上次采样的秒数。遍历返回的 Contact。Target 是目标 Actor，Slot 是胶囊名，Point 和 Normal 用于击中特效，Seconds In Swing 用于排序与音效同步。一次挥刀对同一 Actor 只报告一次普通命中。最后一次姿态也要采样，再执行 **End Swing**。受击中断、切武器、传送时同样结束。
5. 可以用 [Anim Notify State](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-notifies-in-unreal-engine) 标记开始和结束，状态存在攻击者组件上。蓝图 Tick、Notify Tick、Gameplay Ability 只选一个采样来源。第一帧若要立即检查已重叠目标，用同一姿态和 0 秒调用一次 Advance。要保证在同一帧内开始又结束的招式也有样本，可由动画轨迹提供子帧姿态。

### 自定义受击区域、格挡与多段伤害

用 **Read Blade** 检查两个 Socket，或自己构造 FArcBladePose。用 **Read Capsule** 生成 FArcHurtBody，也可以直接指定 A、B 与 Radius。A、B 是两端球心，A=B 代表球。Slot 要在同一 Actor 内唯一且跨帧稳定。自行构造的数组传给 **Begin Swing** 和 **Advance Swing**。

```cpp
#include "ArcEdgeComponent.h"
#include "Components/CapsuleComponent.h"

// Damage window opens. Use the same candidates again at the next sample.
TArray<FArcHurtBody> Bodies;
Bodies.Add(UArcEdgeComponent::ReadCapsule(EnemyCapsule, TEXT("Chest")));
Bodies.Add(UArcEdgeComponent::ReadCapsule(ShieldCapsule, TEXT("Guard"), true));
FArcBladePose Pose;
if (UArcEdgeComponent::ReadBlade(Weapon, TEXT("BladeBase"), TEXT("BladeTip"), Pose))
{
    Edge->BeginSwing(Pose, Bodies);
}
```

每次采样重新读取身体和武器。返回的接触已按区间内时间排序。bStopsBlade 为真的代理产生 bBlocked 接触并立即结束本次挥刀，丢弃更晚的接触。同一时间优先处理格挡。需要多段攻击时，每个有效窗重新 Begin。组件不会替游戏调用 ApplyDamage。判伤、友伤、无敌帧和伤害倍率在游戏侧执行。

**掩体**默认从估计命中时的转轴或刀根向接触点做一条 Visibility 射线，忽略持有者、该目标和 IgnoreCover。只采当前世界几何，首个接触点被挡时当次区间会跳过该目标。建议单独创建只让场景掩体阻挡的 Trace Channel。没有遮挡需求可以关闭 Test Cover。盾牌等需要时序的格挡用移动代理，不要只依赖当前世界射线。

### 检查漏判

| 观测 | 优先检查 |
|---|---|
| Last Step 的 Reseeded 增长 | 新出现、切换 Slot、突然移动的目标只检测当前姿态。提前纳入候选。 |
| bDiscontinuity 或窗口提前关闭 | 超过默认 0.25 s、刀根或转轴位移超过 350 cm、两帧刀向夹角超过 175°、标记失效或切换转轴模式。 |
| Unresolved 大于 0 | 目标无效或超过每个代理的距离检查预算。未决普通命中被跳过，未决盾牌会使整个步骤不输出并关闭攻击窗。优先补姿态，按需提高预算。 |
| 看到刀光但没有接触 | 检查特效是否与真实刀刃对齐，检查 Occluded、有效窗结束帧、碰撞通道和目标身份。 |
| 服务器和本地结果不同 | 确认权威端也在更新骨骼、Socket 和代理。组件不执行网络复制、延迟补偿或回滚。 |

**取样时机**　在折返补测中，256 个应命中的薄目标只看首尾能检测到 16 个，加入时间中点为 224 个，改在转向点采样为 256 个。可在动作数据中保留转向点，然后为两侧的短弧各调用一次 Advance Swing。需要同一时刻真实或可验证的刀刃和目标姿态。详见[反例与转身采样](Validation.md)。

**边界**两个端点无法说明一整圈旋转、折返、多段旋转或骨骼扭转。旋转超过 180° 还可能被误认为更短的反向运动。对这类招式应按真实轨迹分段输入。插件只输出这套几何近似下的接触，不能代替自定义物理或服务端判伤。

[返回首页](../README.md) · [可复现实验](Validation.md)
