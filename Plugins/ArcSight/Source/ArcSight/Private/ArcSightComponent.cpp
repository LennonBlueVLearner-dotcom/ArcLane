#include "ArcSightComponent.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Camera/CameraComponent.h"

UArcSightComponent::UArcSightComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UArcSightComponent::FollowCamera(UCameraComponent* Camera, USceneComponent* PivotComponent, bool bUseViewRotation)
{
    StopFollowing();
    if (!GetWorld() || GetWorld()->GetNetMode()==NM_DedicatedServer ||
        !IsValid(Camera) || !IsValid(PivotComponent) || Camera->GetWorld()!=GetWorld() ||
        PivotComponent->GetWorld()!=GetWorld() || PivotComponent==Camera || PivotComponent->IsAttachedTo(Camera)
        || Camera->bUsePawnControlRotation) return false;
    Output=Camera;
    Anchor=PivotComponent;
    bFromPawn=bUseViewRotation;
    SetComponentTickEnabled(true);
    return true;
}

void UArcSightComponent::StopFollowing()
{
    SetComponentTickEnabled(false);
    Output.Reset();
    Anchor.Reset();
    FollowView=FArcSightView();
    ResetView();
}

void UArcSightComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if (!Output.IsValid() || !Anchor.IsValid() || Anchor->IsAttachedTo(Output.Get()))
    {
        StopFollowing();
        return;
    }
    const APawn* Pawn=Cast<APawn>(GetOwner());
    const FRotator Look=bFromPawn && Pawn ? Pawn->GetViewRotation() : Anchor->GetComponentRotation();
    const FVector Pivot=Anchor->GetComponentLocation();
    const FVector Velocity=bLive && DeltaTime>.0001f ? (Pivot-PrevPivot)/DeltaTime : FVector::ZeroVector;
    FollowView=SolveView(Pivot,Look,Velocity,DeltaTime,FocusTarget,TargetOffset);
    if(!FollowView.bUnsafe)
        Output->SetWorldLocationAndRotation(FollowView.Location,FollowView.Rotation);
}

void UArcSightComponent::ResetView()
{
    bLive = false;
    Hold = 0;
    Watched.Reset();
    MovingFor = 0;
    Last = FArcSightView();
}

FArcSightView UArcSightComponent::SolveView(FVector Pivot, FRotator DesiredRotation, FVector VelocityCmPerSec,
    float DeltaSeconds, AActor* FocusActor, FVector FocusOffset)
{
    FArcSightView Out;
    UWorld* World = GetWorld();
    if (!World || Pivot.ContainsNaN() || DesiredRotation.ContainsNaN() ||
        VelocityCmPerSec.ContainsNaN() || FocusOffset.ContainsNaN() || !FMath::IsFinite(DeltaSeconds))
    {
        ResetView();
        return Out;
    }
    const double Dt = FMath::Clamp(double(DeltaSeconds), 0., .1);
    const double Arm = FMath::Max(1.f, ArmLength);
    const double Yaw = FMath::Clamp(MaxYaw, 0.f, 55.f);
    const double Lift = FMath::Clamp(MaxLift, 0.f, 50.f);
    const bool Cut = !bLive || DeltaSeconds > .25f || FVector::Dist(Pivot, PrevPivot) > FMath::Max(1.f, TeleportCm);
    if (Cut) ResetView();
    Out.bCut = Cut;
    Out.Location = Pivot;
    Out.Rotation = DesiredRotation;
    DesiredRotation.Normalize();
    const auto Shape = FCollisionShape::MakeSphere(FMath::Max(Radius, 1.f));
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArcSight), false, GetOwner());
    for (AActor* A : IgnoreActors) if (IsValid(A)) Params.AddIgnoredActor(A);
    const bool Focus = IsValid(FocusActor);
    const FVector Aim = Focus ? FocusActor->GetActorLocation() + FocusOffset : Pivot;
    if (Focus) Params.AddIgnoredActor(FocusActor);

    auto Occupied = [&](const FVector& P)
    {
        ++Out.Queries;
        return World->OverlapBlockingTestByChannel(P, FQuat::Identity, Channel, Shape, Params);
    };
    if (Occupied(Pivot))
    {
        // Never treat a start penetration as an unobstructed ray or retain stale world positions.
        ResetView();
        return Out;
    }
    auto Sweep = [&](FVector A, FVector B, FHitResult& Hit)
    {
        ++Out.Queries;
        return World->SweepSingleByChannel(Hit, A, B, FQuat::Identity, Channel, Shape, Params);
    };
    auto Reach = [&](FVector A, FVector Back)
    {
        FHitResult Hit;
        return Sweep(A, A + Back * Arm, Hit) ? FMath::Max(0., double(Hit.Distance)-2.) : Arm;
    };
    auto Hidden = [&](FVector Eye)
    {
        if (!Focus) return false;
        ++Out.Queries;
        return World->LineTraceTestByChannel(Eye, Aim, Channel, Params);
    };

    auto Clearance = [&](FVector A,FVector Back)
    {
        FHitResult H;
        ++Out.Queries;
        const auto Padded = FCollisionShape::MakeSphere(Shape.GetSphereRadius()+9.f);
        if(!World->SweepSingleByChannel(H,A,A+Back*Arm,FQuat::Identity,Channel,Padded,Params)) return Arm;
        if(H.bStartPenetrating) return Reach(A,Back);
        return FMath::Min(Arm,H.Distance+7.);
    };

    // Offset coordinates are yaw and pitch in degrees. Negative pitch places the camera higher.
    const FVector2D Options[] = {{0,0}, {Yaw*.66,0}, {-Yaw*.66,0}, {Yaw,0}, {-Yaw,0},
        {0,-Lift*.7}, {0,-Lift}, {Yaw*.77,-Lift*.78}, {-Yaw*.77,-Lift*.78}};
    auto Direction = [&](FVector2D O)
    {
        return -FRotator(FMath::Clamp(DesiredRotation.Pitch+O.Y,-85.,85.), DesiredRotation.Yaw+O.X, 0).Vector();
    };
    const FVector2D Current(Last.YawOffset, Last.PitchOffset);
    const double LeadTime = FMath::Clamp(Anticipation,0.f,.5f);
    const FVector Lead = (VelocityCmPerSec * LeadTime).GetClampedToMaxSize(Arm*.55);
    const FRotator Rate = !Cut && Dt>.0001 ? (DesiredRotation-PrevControl).GetNormalized()*(1./Dt) : FRotator::ZeroRotator;
    const double AheadYaw = FMath::Clamp(Rate.Yaw*LeadTime,-55.,55.);
    const double AheadPitch = FMath::Clamp(Rate.Pitch*LeadTime,-32.,32.);
    const FVector2D Orbit(AheadYaw,AheadPitch);
    const bool Forecast = Lead.SizeSquared()>4. || Orbit.SizeSquared()>1.;
    const double TurnSpeed = FMath::Max(1.f, SteerDegreesPerSecond);
    // A closing door can push an idle camera into an endless chase. Observe the
    // actual blocking primitive, including kinematic motion with no physics velocity.
    FVector ObservedDelta = FVector::ZeroVector;
    FVector AngularDelta = FVector::ZeroVector;
    UPrimitiveComponent* Obstacle = Watched.Get();
    MovingFor = FMath::Max(0.,MovingFor-Dt);
    if (Watched.IsValid())
    {
        const FTransform X = Watched->GetComponentTransform();
        ObservedDelta=X.GetLocation()-LastObstacle.GetLocation();
        FQuat RotationStep=X.GetRotation()*LastObstacle.GetRotation().Inverse();
        RotationStep.EnforceShortestArcWith(FQuat::Identity);
        AngularDelta=RotationStep.ToRotationVector();
        if (!X.Equals(LastObstacle,.001)) MovingFor=.30;
        LastObstacle=X;
    }
    Watched.Reset();
    const bool FastPan = FMath::Abs(Rate.Yaw)>38. || FMath::Abs(Rate.Pitch)>38.;
    const bool StableCenter = MovingFor>0.;
    const bool ClearCone = [&]()
    {
        if (Focus || !Current.IsNearlyZero() || Last.Candidate || !Forecast) return false;
        const double Pad = Lead.Size()+Arm*FMath::DegreesToRadians(Orbit.Size())+10.;
        if (Pad>80.) return false;
        ++Out.Queries;
        FHitResult Wide;
        return !World->SweepSingleByChannel(Wide,Pivot,Pivot+Direction(FVector2D::ZeroVector)*Arm,
            FQuat::Identity,Channel,FCollisionShape::MakeSphere(float(Shape.GetSphereRadius()+Pad)),Params);
    }();
    Hold = FMath::Max(0., Hold-Dt);
    double Best = -DBL_MAX;
    auto Steer = [&](FVector2D Start, FVector2D Goal, double Seconds)
    {
        const double Speed = TurnSpeed * (Goal.IsNearlyZero() ? .55 : 1.);
        const FVector2D D = Goal-Start;
        if (D.Size()<.02) return Goal;
        return Start + D*FMath::Min(1.-FMath::Exp(-20.*Seconds),Seconds*Speed/FMath::Max(.001,D.Size()));
    };
    // Reject tempting shoulders on the far side of a pillar. Test the turn towards
    // each candidate, instead of scoring two clear endpoints separated by a wall.
    for (int32 I = 0; I < UE_ARRAY_COUNT(Options); ++I)
    {
        const FVector2D O = Options[I];
        if (ClearCone || StableCenter || FastPan) break;
        if (I && (O.IsNearlyZero() || (O.Y < 0 && DesiredRotation.Pitch+O.Y < -85))) continue;
        const FVector Back = Direction(O);
        const double Now = Clearance(Pivot, Back);
        const double Future = Forecast ? Clearance(Pivot+Lead, Direction(O+Orbit)) : Now;
        const double Mid = Forecast || (O-Current).Size()>2.
            ? Clearance(Pivot+Lead*.5,Direction((O+Current)*.5+Orbit*.5)) : Now;
        const bool Obscured = Hidden(Pivot+Back*Now);
        const double Bend = FMath::Abs(O.X)*.006 + FMath::Abs(O.Y)*.006;
        const double SwitchCost = I==Last.Candidate ? 0. : (Hold>0 ? .12 : .030);
        const double SideChange = O.X*Current.X < -5. ? .24 : 0.;
        const double Score = (.26*Now + .31*Future + .23*Mid + .20*FMath::Min(Mid,Future))/Arm - Bend - SwitchCost - SideChange
            - (O-Current).Size()*.001 - (Obscured ? .28 : 0.);
        if (Score > Best)
        {
            Best = Score;
            Out.Candidate = I;
        }
        if (I==0 && Now==Arm && Mid==Arm && Future==Arm && !Obscured && (Last.Candidate==0 || Hold==0))
            break;
    }
    if (Out.Candidate != Last.Candidate) Hold = .20;
    const FVector2D Goal = Options[Out.Candidate];
    FVector2D Offset = Cut ? FVector2D::ZeroVector : Steer(Current,Goal,Dt);
    const FVector Back = Direction(Offset);
    const double HardLimit = Reach(Pivot, Back);
    double Limit = HardLimit;
    double RetractRate = 900.;
    if (Forecast && !ClearCone)
    {
        for (double T : {.10,.22,.36,.51,.68,.84,1.})
        {
            // Clamp the angular forecast at each time, not its average speed.
            // A fast flick can reach the angle cap long before the horizon.
            const FVector2D Pan(FMath::Clamp(Rate.Yaw*LeadTime*T,-55.,55.),
                FMath::Clamp(Rate.Pitch*LeadTime*T,-32.,32.));
            const FVector2D Predicted=Steer(Offset,Goal,LeadTime*T)+Pan;
            const double Free=Clearance(Pivot+Lead*T,Direction(Predicted));
            const double Cushion=FastPan && Free<Arm ? FMath::Min(9.,Arm*.03) : 0.;
            Limit=FMath::Min(Limit,FMath::Lerp(FMath::Max(0.,Free-Cushion),Arm,
                FMath::Max(0.,T-(FastPan?.10:0.))*.78));
        }
    }
    // While the pivot moves, also look for rigid blockers near the boom. Their
    // animation can be unrelated to the pivot velocity or the camera turn.
    if (LeadTime>0. && (Forecast || !Goal.IsNearlyZero()))
    {
        ++Out.Queries;
        FHitResult Watch;
        const double Extra=FMath::Min(92.,Arm*.23);
        if(World->SweepSingleByChannel(Watch,Pivot,Pivot+Back*Arm,FQuat::Identity,Channel,
            FCollisionShape::MakeSphere(float(Shape.GetSphereRadius()+Extra)),Params) &&
            !Watch.bStartPenetrating && Watch.GetComponent())
        {
            Watched=Watch.GetComponent();
            LastObstacle=Watch.GetComponent()->GetComponentTransform();
        }
    }
    if (LeadTime>0. && Obstacle && Dt>.0001 && MovingFor>0. &&
        (Forecast || AngularDelta.SizeSquared()>1.e-10))
    {
        // A rigid body's future transform maps back to its current collision pose.
        // Also protect this frame's eye against motion before the next update.
        const FVector Origin=Obstacle->GetComponentLocation();
        const double SampleDt=FMath::Max(.0001,double(DeltaSeconds));
        const double MotionRate=(ObservedDelta.Size()+Arm*.25*AngularDelta.Size())/SampleDt;
        RetractRate+=FMath::Min(600.,MotionRate*.55);
        auto FutureBlock=[&](double Delay,FVector OriginAtTime,FVector BackAtTime,double Weight)
        {
            const FVector Shift=(ObservedDelta*(Delay/SampleDt)).GetClampedToMaxSize(Arm*.40);
            const FQuat Undo=FQuat::MakeFromRotationVector((-AngularDelta*(Delay/SampleDt)).GetClampedToMaxSize(1.1));
            const FVector Relative=Origin+Undo.RotateVector(OriginAtTime-Origin-Shift);
            FHitResult H;
            if (Sweep(Relative,Relative+Undo.RotateVector(BackAtTime)*Arm,H) &&
                H.GetComponent()==Obstacle && !H.bStartPenetrating)
            {
                const double Free=FMath::Max(0.,double(H.Distance)-5.);
                Limit=FMath::Min(Limit,FMath::Lerp(Free,Arm,Weight));
            }
        };
        const double GuardTime=FMath::Min(LeadTime,FMath::Clamp(Dt*1.5,.09,.12));
        FutureBlock(GuardTime,Pivot,Back,0.);
        for(double T : {.10,.22,.36,.51,.68,.84,1.})
        {
            const double Delay=LeadTime*T;
            const FVector Predicted=Direction(Steer(Offset,Goal,Delay)+Orbit*T);
            const double Weight=FMath::Max(0.,(Delay-GuardTime)/LeadTime)*.74;
            FutureBlock(Delay,Pivot+Lead*T,Predicted,Weight);
        }
    }
    // A movable obstacle may approach even when the pivot is still. A short
    // graduated envelope around the ray starts retracting before direct contact.
    if (LeadTime>0. && !Forecast && Goal.IsNearlyZero())
    {
        if (Obstacle && Dt>.0001 && ObservedDelta.SizeSquared()>.001)
        {
            // Re-express the next boom in the translating blocker's current frame.
            // A different hit is not evidence about this moving part.
            for (double Delay : {Dt,FMath::Min(.15,LeadTime)})
            {
                const FVector Relative=Pivot-(ObservedDelta*(Delay/Dt)).GetClampedToMaxSize(Arm*.25);
                FHitResult H;
                if (Sweep(Relative,Relative+Back*Arm,H) && H.GetComponent()==Obstacle && !H.bStartPenetrating)
                    Limit=FMath::Min(Limit,FMath::Max(0.,double(H.Distance)-3.));
            }
        }
        for (double F : {.10,.29,.49,.69,.89})
        {
            const double Margin=F*FMath::Min(80.,Arm*.19);
            const double Extra=Margin+Shape.GetSphereRadius();
            FHitResult H;
            ++Out.Queries;
            if (World->SweepSingleByChannel(H,Pivot,Pivot+Back*Arm,FQuat::Identity,Channel,
                FCollisionShape::MakeSphere(float(Extra)),Params) && !H.bStartPenetrating)
            {
                if(H.GetComponent() && !Watched.IsValid())
                {
                    Watched=H.GetComponent();
                    LastObstacle=H.GetComponent()->GetComponentTransform();
                }
                const double D=FMath::Min(Arm,H.Distance+Margin);
                Limit=FMath::Min(Limit,FMath::Lerp(D,Arm,F));
            }
        }
    }
    if (!Cut)
    {
        Limit=FMath::Min(HardLimit,FMath::Max(Limit,Last.Distance - RetractRate*Dt));
        const double Recovery = FMath::Min(FMath::Max(1.f, ReturnCmPerSecond)*Dt,
            (Arm-Last.Distance)*(1.-FMath::Exp(-6.*Dt)));
        Limit = FMath::Min(Limit, Last.Distance+FMath::Max(0.,Recovery));
    }
    FVector Eye = Pivot+Back*Limit;
    if (!Cut && !Last.Location.Equals(Eye, .01))
    {
        FHitResult Cross;
        if (Sweep(Last.Location, Eye, Cross))
        {
            // Stay on the new boom. Freezing on the previous contact can leave
            // the eye stuck until the pivot moves beyond the obstacle.
            bool Connected=false;
            if (!Cross.bStartPenetrating)
            {
                // Find a safe connection along this frame's boom. Refine a
                // coarse success rather than jumping all the way to a fraction.
                double Failed=1.;
                for(double F : {.95,.82,.66,.43,.19,0.})
                {
                    const FVector Short=Pivot+Back*(Limit*F);
                    FHitResult Check;
                    if(Sweep(Last.Location,Short,Check))
                    {
                        Failed=F;
                        continue;
                    }
                    double Safe=F;
                    // All accepted points have an unobstructed pivot segment
                    // because the current boom was already hard limited.
                    for(int It=0;It<3;++It)
                    {
                        const double Mid=(Safe+Failed)*.5;
                        if (Sweep(Last.Location,Pivot+Back*(Limit*Mid),Check)) Failed=Mid;
                        else Safe=Mid;
                    }
                    Eye=Pivot+Back*(Limit*Safe);
                    Connected=true;
                    break;
                }
                // If the two booms graze opposite sides of a corner, first
                // pull along the previous ray. Never hold a stale transform:
                // the fallback contracts each frame and both paths are tested.
                const double Progress=FMath::Max(2.,1200.*Dt);
                if(bReframe && Last.Distance>Progress && (!Connected || (Eye-Last.Location).Size()>Progress*1.6))
                {
                    const FVector OldRay=(Last.Location-Pivot).GetSafeNormal();
                    const double Shorter=FMath::Min(Arm,FMath::Min(double(Last.Distance),(Last.Location-Pivot).Size())-Progress);
                    const FRotator Lag=((-OldRay).Rotation()-DesiredRotation).GetNormalized();
                    const FVector2D Backoff(FMath::Clamp(Lag.Yaw,-Yaw,Yaw),FMath::Clamp(Lag.Pitch,-Lift,0.));
                    const FVector Retreat=Pivot+Direction(Backoff)*Shorter;
                    FHitResult Check;
                    if(Shorter>0. &&
                        (!Connected || (Retreat-Last.Location).Size()<(Eye-Last.Location).Size()) &&
                        !Sweep(Pivot,Retreat,Check) && !Sweep(Last.Location,Retreat,Check))
                    {
                        Eye=Retreat;
                        Offset=Backoff;
                        Connected=true;
                    }
                }
            }
            Out.bCut=!Connected;
        }
    }
    if (Occupied(Eye))
    {
        Eye = Pivot;
        Out.bCut = true;
    }
    Out.bUnsafe = false;
    Out.Distance = FVector::Dist(Eye, Pivot);
    Out.Location = Eye;
    const FRotator Look = Out.Distance>.01 ? (Pivot-Eye).Rotation() : DesiredRotation;
    if (bReframe) Out.Rotation = FRotator(Look.Pitch,Look.Yaw,DesiredRotation.Roll);
    Out.YawOffset = Offset.X;
    Out.PitchOffset = Offset.Y;
    Out.bFocusBlocked = Hidden(Eye);
    PrevPivot = Pivot;
    PrevControl = DesiredRotation;
    bLive = true;
    Last = Out;
    return Out;
}
