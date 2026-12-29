# 为什么做镜头避障和近战判定

上一轮 CityLight 和 TideLite 把渲染、交互反馈和计算预算放在一起讨论。这次继续沿用“能在游戏里开关比较、可以独立迁移、把代价测出来”的做法，试验同一段战斗中更直接影响操作判断的两个问题。

## 遇障时，角色在画面里有多大

[UE 5.9 弹簧臂说明](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-spring-arm-components-in-unreal-engine)与 [USpringArmComponent 接口](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/USpringArmComponent)介绍了探测半径、通道和相机延迟。核对本机 5.9 的 `SpringArmComponent.cpp` 可以看到，默认碰撞检查从臂原点扫向期望机位，发生阻挡时采用命中的球心位置。沿着柱子切线移动时，两帧之间可能从整条臂缩到一半。角色投影因此迅速放大。

社区有[不平整表面上的抖动反馈](https://forums.unrealengine.com/t/camera-bug-jitterring-with-a-spring-arm-against-landscape-or-mesh/2446226)和[移出障碍后的突跳讨论](https://forums.unrealengine.com/t/smooth-spring-arm-for-third-person/535849)。这些帖子有复现线索，无法证明所有项目都会遇到相同问题。先检查角色、装备和近景装饰的碰撞响应。固定地图可以使用 [Camera Blocking Volume](https://dev.epicgames.com/documentation/unreal-engine/volume-actors-in-unreal-engine) 简化表面。项目已采用 Gameplay Cameras 时，可先试 [Collision Push](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/GameplayCameras/UCollisionPushCameraNode?application_version=5.8) 和 [Occlusion Material](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-camera-system-quick-start)。前一个链接描述 5.8 的节点，后一个是 5.9 快速入门。

**这里要验证的假设**是用小幅偏航或抬高绕过局部障碍，在无解前主动缩短臂长，可以降低急剧推拉。代价是额外查询、自动转向和预测错误。横穿高柱时，左右两个静态候选机位都可能安全，中间却隔着墙。所以还要测相邻两帧间的球扫、实际总路程、换侧和切镜。

## 两帧之间，刀到底走过哪里

[低帧率下挥刀结果变化](https://forums.unrealengine.com/t/sphere-trace-melee-on-lower-fps/137216)与[双 Socket 检测仍有空隙](https://forums.unrealengine.com/t/collision-traces-has-gaps-need-help/774447)给出了两种常见情形。根据 [UE Trace 概览](https://dev.epicgames.com/documentation/en-us/unreal-engine/traces-in-unreal-engine---overview)和 [SphereTraceMulti](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UKismetSystemLibrary/SphereTraceMulti)，一次球扫沿给定直线运动，按通道返回直到首个阻挡命中的查询结果。旋转武器的刀尖走弧线。即使两端都覆盖，直线仍可能漏掉外弧或误穿内圈。

公开先例包括 [MeleeTrace 的 Socket 插值](https://github.com/rlewicki/MeleeTrace)和 [Sampled Trace 的动画轨迹采样](https://www.fab.com/listings/f501ec17-aabe-404a-a20e-58936af068e9?lang=en)。如果动画已知且存在高速反向、转身或多段斩，保留动画曲线的中间姿态很有价值。本项目用两次采样近似一次短弧，可接收额外子帧，但仅凭两个端点无法恢复绕圈。目标一侧必须同时运动，否则快速横移穿刀仍会漏。

**这里要验证的假设**是让刀刃和目标胶囊共用时间参数，按距离下界剔除整个时间段，再从早到晚搜索剩余区间。这样可以计算命中先后，处理盾牌和同一挥刀内重复打击。预算耗尽要能被游戏察觉。选用球体、胶囊和直刀是为控制接入和测试成本，复杂物体可以用多段近似。

## 比较范围

镜头基线是真实 USpringArmComponent，关闭位置和旋转延迟，探球半径、期望长度、输入、场景一致。武器基线分别为每帧完整刀段检测和沿长度均布 9 点的相邻帧直线扫掠。对照只对应这三种具体设置。没有测量第三方插件性能，也没有复现其源码。官方资料与社区案例用于确认接口和选题，本目录的图像、对照数据及实现由本地实验产生。

[接入说明](Integration.md) · [实验记录](Validation.md) · [项目首页](../README.md)
