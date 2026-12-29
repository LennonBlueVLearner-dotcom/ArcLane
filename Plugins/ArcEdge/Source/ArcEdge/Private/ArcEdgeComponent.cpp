#include "ArcEdgeComponent.h"

#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace ArcEdge
{
static bool Valid(const FArcBladePose& P)
{
    return !P.Base.ContainsNaN() && !P.Tip.ContainsNaN() && (!P.bOrbit || !P.Anchor.ContainsNaN())
        && (P.Tip-P.Base).SizeSquared() > .0001;
}

static bool Valid(const FArcHurtBody& B)
{
    return !B.A.ContainsNaN() && !B.B.ContainsNaN() && FMath::IsFinite(B.Radius) && B.Radius >= 0;
}

static FVector Pivot(const FArcBladePose& P)
{
    return P.bOrbit ? P.Anchor : P.Base;
}

struct FMotion
{
    FVector Root, Travel, A, B, DA, DB, Axis;
    double Angle;
    double AngularBound;
    double Curvature;

    bool Set(const FArcBladePose& First, const FArcBladePose& Last)
    {
        if (First.bOrbit != Last.bOrbit || !Valid(First) || !Valid(Last)) return false;
        Root = Pivot(First);
        Travel = Pivot(Last)-Root;
        const FVector U = (First.Tip-First.Base).GetSafeNormal();
        const FVector V = (Last.Tip-Last.Base).GetSafeNormal();
        const FVector Cross = U ^ V;
        Angle = FMath::Atan2(Cross.Size(), U | V);
        // Two antipodal directions don't tell us which side the swing took.
        if (Angle > FMath::DegreesToRadians(175.)) return false;
        Axis = Angle > 1.e-10 ? Cross/Cross.Size() : FVector::UpVector;
        const FQuat Undo(Axis, -Angle);
        A = First.Base-Root;
        B = First.Tip-Root;
        DA = Undo.RotateVector(Last.Base-Pivot(Last))-A;
        DB = Undo.RotateVector(Last.Tip-Pivot(Last))-B;
        AngularBound = FMath::Max(DA.Size()+Angle*FMath::Max(A.Size(),(A+DA).Size()),
            DB.Size()+Angle*FMath::Max(B.Size(),(B+DB).Size()));
        // Bound the second derivative of each rotated endpoint by differentiating
        // Q(t) * (a + t da) twice. The root translates linearly.
        Curvature = Angle*Angle*FMath::Max(FMath::Max(A.Size(), (A+DA).Size()), FMath::Max(B.Size(),(B+DB).Size()))
            + 2.*Angle*FMath::Max(DA.Size(),DB.Size());
        return true;
    }

    void At(double T, FVector& Base, FVector& Tip) const
    {
        const FQuat Q(Axis,Angle*T);
        const FVector Center = Root+Travel*T;
        Base = Center + Q.RotateVector(A+DA*T);
        Tip = Center + Q.RotateVector(B+DB*T);
    }
};

// Minimize on all four edges of the parameter square, then its interior. A small
// crossing angle alone does not imply parallel lines for a long thin capsule.
static void Closest(FVector A,FVector B,FVector U,FVector V,FVector& P,FVector& Q)
{
    const FVector D=B-A, E=V-U, Offset=U-A;
    const double D2=D.SizeSquared(), E2=E.SizeSquared();
    const auto ClampPoint=[](FVector X,FVector Root,FVector Axis,double Len2)
    {
        return Len2>1.e-20 ? Root+Axis*FMath::Clamp(((X-Root)|Axis)/Len2,0.,1.) : Root;
    };
    P=ClampPoint(U,A,D,D2);
    Q=U;
    if (E2<=1.e-20) return;
    const FVector Normal=D^E;
    const double Den=Normal.SizeSquared();
    if (Den>D2*E2*1.e-24)
    {
        const double S=((Offset^E)|Normal)/Den;
        const double T=((Offset^D)|Normal)/Den;
        if(S>=0. && S<=1. && T>=0. && T<=1.)
        {
            P=A+D*S;
            Q=U+E*T;
            return;
        }
    }
    auto Prefer=[&](FVector X,FVector Y)
    {
        if ((X-Y).SizeSquared()<(P-Q).SizeSquared()){P=X;Q=Y;}
    };
    Prefer(ClampPoint(V,A,D,D2),V);
    Prefer(A,ClampPoint(A,U,E,E2));
    Prefer(B,ClampPoint(B,U,E,E2));
}

// Search intervals in chronological order. Distance between two segments can change no
// faster than the sum of their maximum endpoint speeds in a common translating frame.
static EArcTestResult Intersect(const FMotion& M, const FArcHurtBody& Start, const FArcHurtBody& End,
    double Width, double Slop, int32 Budget, FArcContact& Out, int32& Checks)
{
    Checks = 0;
    if (!Valid(Start) || !Valid(End) || !FMath::IsFinite(Width) || !FMath::IsFinite(Slop))
        return EArcTestResult::InvalidPose;
    Width = FMath::Max(0.,Width);
    Slop = FMath::Clamp(Slop,.001,1.);
    Budget = FMath::Clamp(Budget,8,4096);
    const FVector VA = End.A-Start.A;
    const FVector VB = End.B-Start.B;
    const double DR = double(End.Radius)-Start.Radius;
    const double Speed = M.AngularBound + FMath::Max((VA-M.Travel).Size(),(VB-M.Travel).Size()) + FMath::Abs(DR);
    FVector P,Q;
    auto Gap = [&](double T)
    {
        ++Checks;
        FVector Base,Tip;
        M.At(T,Base,Tip);
        Closest(Base,Tip,Start.A+VA*T,Start.B+VB*T,P,Q);
        return (P-Q).Size() - (Width+Start.Radius+DR*T);
    };
    auto Report = [&](double T, double D)
    {
        Out.Target = End.Target;
        Out.Slot = End.Slot;
        Out.Fraction = T;
        Out.SeparationCm = D;
        Out.Normal = (P-Q).GetSafeNormal(1.e-10,FVector::UpVector);
        Out.Point = Q+Out.Normal*(Start.Radius+DR*T);
        Out.bBlocked = End.bStopsBlade;
        return EArcTestResult::Contact;
    };
    const double First = Gap(0);
    if (First <= 0) return Report(0,First);
    if (First > Speed) return EArcTestResult::Miss;

    struct FSpan { double Center, Half; };
    FSpan Stack[48];
    int32 N = 1;
    Stack[0] = {.5,.5};
    while (N)
    {
        if (Checks >= Budget) return EArcTestResult::BudgetExceeded;
        const FSpan S = Stack[--N];
        const double D = Gap(S.Center);
        const double MaxChange = S.Half * Speed;
        if (D > MaxChange + 1.e-8) continue;
        // Report an actual interior witness when available. Only the final 1e-6 cm
        // of uncertainty is treated as tangency. This prevents grazing near-misses
        // from becoming positive solely because of the stopping tolerance.
        if ((MaxChange <= Slop && D <= 0.) || MaxChange <= 1.e-6) return Report(S.Center,D);
        if (D > 0.)
        {
            // In the normal at this midpoint, both target endpoints and the radius
            // are affine. Each blade projection differs from its endpoint chord by
            // at most max|x''| * (2*Half)^2 / 8. A common gap excludes the full span.
            const FVector Normal = (P-Q).GetSafeNormal(1.e-18);
            auto Projection = [&](double T)
            {
                FVector BladeA, BladeB;
                M.At(T,BladeA,BladeB);
                const FVector Origin = Start.A+VA*T;
                return FMath::Min((BladeA-Origin)|Normal,(BladeB-Origin)|Normal)
                    - FMath::Max(0.,(Start.B+VB*T-Origin)|Normal) - (Width+Start.Radius+DR*T);
            };
            const double Pad = .5*M.Curvature*S.Half*S.Half+1.e-8;
            if (Projection(S.Center-S.Half)>Pad && Projection(S.Center+S.Half)>Pad) continue;
        }
        if (N+2 > UE_ARRAY_COUNT(Stack)) return EArcTestResult::BudgetExceeded;
        const double H = S.Half*.5;
        Stack[N++] = {S.Center+H,H};
        Stack[N++] = {S.Center-H,H};
    }
    return EArcTestResult::Miss;
}
}

UArcEdgeComponent::UArcEdgeComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

FArcHurtBody UArcEdgeComponent::ReadCapsule(UCapsuleComponent* Capsule, FName Slot, bool bStopsBlade)
{
    FArcHurtBody Body;
    if (IsValid(Capsule))
    {
        Body.Target = Capsule->GetOwner();
        Body.Slot = Slot;
        Body.bStopsBlade = bStopsBlade;
        Body.Radius = Capsule->GetScaledCapsuleRadius();
        const FVector Half = Capsule->GetUpVector() * FMath::Max(0.f,Capsule->GetScaledCapsuleHalfHeight()-Body.Radius);
        Body.A = Capsule->GetComponentLocation()-Half;
        Body.B = Capsule->GetComponentLocation()+Half;
    }
    return Body;
}

bool UArcEdgeComponent::ReadBlade(USceneComponent* Weapon, FName BaseSocket, FName TipSocket, FArcBladePose& Pose)
{
    Pose = FArcBladePose();
    if (!IsValid(Weapon) || !Weapon->DoesSocketExist(BaseSocket) || !Weapon->DoesSocketExist(TipSocket)) return false;
    Pose.Base = Weapon->GetSocketLocation(BaseSocket);
    Pose.Tip = Weapon->GetSocketLocation(TipSocket);
    return ArcEdge::Valid(Pose);
}

namespace ArcEdge
{
static TArray<FArcHurtBody> Capsules(const TArray<UCapsuleComponent*>& Targets)
{
    TArray<FArcHurtBody> Result;
    Result.Reserve(Targets.Num());
    for (auto* Target : Targets)
        if (IsValid(Target)) Result.Add(UArcEdgeComponent::ReadCapsule(Target,Target->GetFName()));
    return Result;
}

static FArcBladePose Markers(USceneComponent* Base, USceneComponent* Tip, USceneComponent* Center)
{
    FArcBladePose Pose;
    Pose.Base=Base->GetComponentLocation();
    Pose.Tip=Tip->GetComponentLocation();
    Pose.bOrbit=IsValid(Center);
    if(Pose.bOrbit) Pose.Anchor=Center->GetComponentLocation();
    return Pose;
}
}

bool UArcEdgeComponent::BeginMarkerSwing(USceneComponent* BaseMarker, USceneComponent* TipMarker,
    const TArray<UCapsuleComponent*>& Targets, USceneComponent* OrbitPivot)
{
    if(!IsValid(BaseMarker) || !IsValid(TipMarker) || (OrbitPivot && !IsValid(OrbitPivot)))
    {
        EndSwing();
        return false;
    }
    BeginSwing(ArcEdge::Markers(BaseMarker,TipMarker,OrbitPivot),ArcEdge::Capsules(Targets));
    if (bActive)
    {
        Grip=BaseMarker;
        PointMarker=TipMarker;
        CenterMarker=OrbitPivot;
        bHasCenter=OrbitPivot!=nullptr;
    }
    return bActive;
}

TArray<FArcContact> UArcEdgeComponent::AdvanceMarkerSwing(const TArray<UCapsuleComponent*>& Targets, float DeltaSeconds)
{
    if (!bActive) return {};
    if (!Grip.IsValid() || !PointMarker.IsValid() || (bHasCenter && !CenterMarker.IsValid()))
    {
        LastStep=FArcEdgeStats();
        LastStep.bDiscontinuity=true;
        EndSwing();
        return {};
    }
    return AdvanceSwing(ArcEdge::Markers(Grip.Get(),PointMarker.Get(),CenterMarker.Get()),
        ArcEdge::Capsules(Targets),DeltaSeconds);
}

EArcTestResult UArcEdgeComponent::TestInterval(const FArcBladePose& From, const FArcBladePose& To,
    const FArcHurtBody& PreviousBody, const FArcHurtBody& CurrentBody, FArcContact& Contact, int32& Checks) const
{
    Contact = FArcContact();
    Checks = 0;
    ArcEdge::FMotion M;
    if (!M.Set(From,To)) return EArcTestResult::InvalidPose;
    return ArcEdge::Intersect(M,PreviousBody,CurrentBody,BladeRadius,ToleranceCm,MaxChecksPerBody,Contact,Checks);
}

void UArcEdgeComponent::BeginSwing(const FArcBladePose& Pose, const TArray<FArcHurtBody>& Bodies)
{
    EndSwing();
    LastStep = FArcEdgeStats();
    PreviousPose = Pose;
    Previous = Bodies;
    bActive = ArcEdge::Valid(Pose);
    LastStep.bDiscontinuity = !bActive;
    if (!bActive) Previous.Reset();
}

void UArcEdgeComponent::EndSwing()
{
    bActive = false;
    Clock = 0;
    Grip.Reset();
    PointMarker.Reset();
    CenterMarker.Reset();
    bHasCenter=false;
    Previous.Reset();
    Consumed.Reset();
}

TArray<FArcContact> UArcEdgeComponent::AdvanceSwing(const FArcBladePose& Pose,
    const TArray<FArcHurtBody>& Bodies, float DeltaSeconds)
{
    LastStep = FArcEdgeStats();
    TArray<FArcContact> Results;
    if (!bActive) return Results;
    const double MaxTravel = FMath::Max(1.f,TeleportCm);
    ArcEdge::FMotion M;
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<0 || DeltaSeconds>MaxGapSeconds ||
        !M.Set(PreviousPose,Pose) || M.Travel.Size()>MaxTravel || (Pose.Base-PreviousPose.Base).Size()>MaxTravel)
    {
        LastStep.bDiscontinuity = true;
        EndSwing();
        return Results;
    }
    TMultiMap<AActor*,int32> History;
    History.Reserve(Previous.Num());
    for (int32 I=0; I<Previous.Num(); ++I)
        if (IsValid(Previous[I].Target)) History.Add(Previous[I].Target.Get(),I);

    TArray<FArcContact,TInlineAllocator<8>> Sorted;
    bool BlockerUncertain = false;
    for (const FArcHurtBody& Body : Bodies)
    {
        AActor* Victim = Body.Target.Get();
        if (!IsValid(Victim) || Victim==GetOwner() || (!Body.bStopsBlade && Consumed.Contains(Victim))) continue;
        const FArcHurtBody* Old = nullptr;
        for (auto It = History.CreateKeyIterator(Victim); It; ++It)
        {
            const auto& B = Previous[It.Value()];
            if (B.Slot==Body.Slot && B.bStopsBlade==Body.bStopsBlade)
            {
                Old = &B;
                break;
            }
        }
        // Don't retroactively sweep a new or teleported victim through the whole window.
        const bool Reseed = !Old || (Body.A-Old->A).Size()>MaxTravel || (Body.B-Old->B).Size()>MaxTravel;
        int32 Checks = 0;
        FArcContact Hit;
        EArcTestResult Status;
        if (Reseed)
        {
            ++LastStep.Reseeded;
            Status = TestInterval(Pose,Pose,Body,Body,Hit,Checks);
            Hit.Fraction = 1;
        }
        else Status = ArcEdge::Intersect(M,*Old,Body,BladeRadius,ToleranceCm,MaxChecksPerBody,Hit,Checks);
        ++LastStep.Tested;
        LastStep.DistanceChecks += Checks;
        if (Status == EArcTestResult::Miss) continue;
        if (Status != EArcTestResult::Contact)
        {
            ++LastStep.Unresolved;
            BlockerUncertain |= Body.bStopsBlade;
            continue;
        }
        if (bTestCover && GetWorld())
        {
            FCollisionQueryParams Params(SCENE_QUERY_STAT(ArcEdgeCover),false,GetOwner());
            Params.AddIgnoredActor(Victim);
            for (AActor* A : IgnoreCover) if (IsValid(A)) Params.AddIgnoredActor(A);
            const FVector Origin = M.Root + M.Travel*Hit.Fraction;
            if (GetWorld()->LineTraceTestByChannel(Origin,Hit.Point,CoverChannel,Params))
            {
                ++LastStep.Occluded;
                continue;
            }
        }
        Hit.SecondsInSwing = Clock+DeltaSeconds*Hit.Fraction;
        Sorted.Add(Hit);
    }
    if (BlockerUncertain)
    {
        EndSwing();
        return Results;
    }
    Clock += DeltaSeconds;
    PreviousPose = Pose;
    Previous = Bodies;
    Sorted.StableSort([](const FArcContact& A,const FArcContact& B){
        return A.Fraction==B.Fraction ? A.bBlocked && !B.bBlocked : A.Fraction<B.Fraction;
    });
    for (const auto& Hit : Sorted)
    {
        if (Hit.bBlocked)
        {
            Results.Add(Hit);
            EndSwing();
            break;
        }
        if (Consumed.Contains(Hit.Target.Get())) continue;
        Consumed.Add(Hit.Target.Get());
        Results.Add(Hit);
    }
    return Results;
}
