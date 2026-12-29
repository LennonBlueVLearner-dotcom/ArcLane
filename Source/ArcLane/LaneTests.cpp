#include "ArcLaneMode.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace Court;

namespace
{
FArcBladePose Swing(double Degrees, V Offset=V::ZeroVector)
{
    FArcBladePose P;
    P.bOrbit=true;
    P.Anchor=Offset;
    const V D=Polar(FMath::DegreesToRadians(Degrees));
    P.Base=Offset+D*60;
    P.Tip=Offset+D*182;
    return P;
}
FArcHurtBody Sphere(V Center,float R=8.f,AActor* Victim=nullptr)
{
    FArcHurtBody B;
    B.Target=Victim;
    B.A=B.B=Center;
    B.Radius=R;
    return B;
}
double Microseconds(){return FPlatformTime::Seconds()*1000000.;}
}

bool AArcLaneMode::RunChecks()
{
    int32 Failures=0,Assertions=0;
    auto Expect=[&](bool Pass,const TCHAR* Label)
    {
        ++Assertions;
        if(!Pass)
        {
            ++Failures;
            if(Failures<30) {UE_LOG(LogTemp,Error,TEXT("ARCLANE_ASSERT %s"),Label);}
        }
    };
    auto Save=[&](const TCHAR* Name,const FString& Value)
    {
        Expect(FFileHelper::SaveStringToFile(Value,*(CaptureDir/Name),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),Name);
    };
    FString CameraCSV=TEXT("trial,hz,frame,native_cm,sight_cm,native_step,sight_step,yaw_offset,pitch_offset,choice,queries,cut,unsafe,overlap,blocked,native_us,sight_us\n");
    int32 Safety=0;
    Sight->ResetView();
    Expect(Sight->SolveView(V(-260,0,115),FRotator::ZeroRotator,V::ZeroVector,.016f).bUnsafe,TEXT("pivot inside pillar"));
    const auto Clear=Sight->SolveView(V(800,220,115),FRotator(-13,0,0),V::ZeroVector,.016f);
    Expect(!Clear.bUnsafe && Clear.bCut && Clear.Distance>429,TEXT("clean recovery after invalid pivot"));
    const auto Far=Sight->SolveView(V(132,400,115),FRotator(-13,0,0),V::ZeroVector,.016f);
    Expect(!Far.bUnsafe && Far.bCut,TEXT("teleport camera"));
    Targets[0]->SetActorLocation(V(-1150,0,122));
    // Face the door with the camera on the opposite side from the target.
    const auto Aim=Sight->SolveView(V(-540,0,122),FRotator(-12,180,0),V::ZeroVector,.016f,Targets[0]);
    Expect(Aim.bFocusBlocked,TEXT("focus behind door"));
    for(int Hz:{15,30,60,120})
    for(int Trial:{2,4,5,6,7,8,9})
    {
        const float Dt=1.f/Hz;
        V OldPivot=V::ZeroVector,OldEye=V::ZeroVector,OldBoom=V::ZeroVector;
        Sight->ResetView();
        for(int F=0;F<=Hz*6;++F)
        {
            FRotator Control; V Gate;
            const V Pivot=Path(Trial,double(F)/Hz,Control,Gate)+Up(115);
            Door->SetWorldLocation(Gate);
            const V Vel=F ? (Pivot-OldPivot)*Hz : V::ZeroVector;
            const double T0=Microseconds();
            const V Boom=NativeEye(Pivot,Control,Dt);
            const double T1=Microseconds();
            const FArcSightView S=Sight->SolveView(Pivot,Control,Vel,Dt);
            const double T2=Microseconds();
            const bool Overlap=GetWorld()->OverlapBlockingTestByChannel(S.Location,FQuat::Identity,ECC_Camera,
                FCollisionShape::MakeSphere(Sight->Radius-.1f));
            const bool Blocked=GetWorld()->LineTraceTestByChannel(Pivot,S.Location,ECC_Camera);
            if(Overlap || S.bUnsafe || Blocked) ++Safety;
            Expect(!S.Location.ContainsNaN() && !S.Rotation.ContainsNaN() && S.Distance<=Sight->ArmLength+.01 && S.Queries<=54,TEXT("view bounds"));
            if(Trial==9) Expect(FVector::Dist(Boom,S.Location)<.1 && S.Distance>429,TEXT("match native in open space"));
            CameraCSV+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%d,%.3f,%.3f\n"),
                Trial,Hz,F,FVector::Dist(Pivot,Boom),S.Distance,F?FVector::Dist(OldBoom,Boom):0.,
                F?FVector::Dist(OldEye,S.Location):0.,S.YawOffset,S.PitchOffset,S.Candidate,S.Queries,
                int(S.bCut),int(S.bUnsafe),int(Overlap),int(Blocked),T1-T0,T2-T1);
            OldPivot=Pivot;
            OldEye=S.Location;
            OldBoom=Boom;
        }
    }
    Expect(Safety==0,TEXT("no pivot occlusions or sphere penetrations"));
    Save(TEXT("camera.csv"),CameraCSV);
    UE_LOG(LogTemp,Display,TEXT("ARCLANE_CAMERA safety=%d"),Safety);

    Door->SetWorldLocation(V(-824,0,170));
    FArcContact Hit;
    int32 Checks=0;
    const auto A=Swing(-70), B=Swing(70);
    const FArcHurtBody Mid=Sphere(V(120,0,0),8,Targets[0]);
    auto Pair=[&](FArcBladePose L,FArcBladePose R,FArcHurtBody Before,FArcHurtBody After)
    {
        return Edge->TestInterval(L,R,Before,After,Hit,Checks);
    };
    using ER=EArcTestResult;
    Expect(Pair(A,B,Mid,Mid)==ER::Contact && Hit.Fraction>.44 && Hit.Fraction<.48,TEXT("arc first touch"));
    const FArcHurtBody Hole=Sphere(V(24,0,0));
    Expect(Pair(A,B,Hole,Hole)==ER::Miss,TEXT("inner blind radius"));
    Expect(Pair(Swing(0),Swing(0),Sphere(V(126,-73,0)),Sphere(V(126,73,0)))==ER::Contact,TEXT("target crosses still blade"));
    auto Thin=Sphere(V(60,-.45,3.998),1);
    Thin.B=V(182,.45,3.998);
    Expect(Pair(Swing(0),Swing(0),Thin,Thin)==ER::Contact,TEXT("nearly parallel contact in segment interior"));
    Thin.A.Z=Thin.B.Z=4.002;
    Expect(Pair(Swing(0),Swing(0),Thin,Thin)==ER::Miss,TEXT("nearly parallel gap"));
    Expect(Pair(Swing(0),Swing(180),Mid,Mid)==ER::InvalidPose,TEXT("ambiguous 180 degrees"));
    Expect(Pair(FArcBladePose(),A,Mid,Mid)==ER::InvalidPose,TEXT("zero length"));
    const V Large(2.6e7,-9.4e7,71300);
    const auto Remote=Sphere(Large+V(120,0,0));
    Expect(Pair(Swing(-70,Large),Swing(70,Large),Remote,Remote)==ER::Contact,TEXT("world-space precision"));
    Edge->MaxChecksPerBody=8;
    Expect(Pair(A,B,Mid,Mid)==ER::BudgetExceeded && Checks==8,TEXT("explicit budget exit"));
    Edge->MaxChecksPerBody=256;
    FArcHurtBody Late=Sphere(Polar(.73,155),8,Targets[1]);
    FArcHurtBody Early=Sphere(Polar(-.72,155),8,Targets[2]);
    FArcHurtBody Twin=Early; Twin.Slot=TEXT("head");
    FArcHurtBody Shield=Mid;
    Shield.bStopsBlade=true;
    Edge->bTestCover=false;
    TArray<FArcHurtBody> Set={Late,Shield,Twin,Early};
    Edge->BeginSwing(A,Set);
    const auto Ordered=Edge->AdvanceSwing(B,Set,.1f);
    Expect(Ordered.Num()==2 && Ordered[0].Target==Early.Target && Ordered[1].bBlocked && !Edge->bActive,TEXT("shield cutoff, sorted and deduped"));
    Set={Late,Mid,Twin,Early};
    Edge->BeginSwing(A,Set);
    Expect(Edge->AdvanceSwing(B,Set,.1f).Num()==3,TEXT("multi-hit"));
    Expect(Edge->AdvanceSwing(A,Set,.1f).IsEmpty(),TEXT("one per swing"));
    Edge->BeginSwing(A,Set);
    Expect(Edge->AdvanceSwing(B,Set,.1f).Num()==3,TEXT("new swing resets"));
    Expect(Edge->AdvanceSwing(A,Set,.5f).IsEmpty() && Edge->LastStep.bDiscontinuity && !Edge->bActive,TEXT("time gap"));
    Edge->BeginSwing(A,Set);
    Expect(Edge->AdvanceSwing(Swing(70,Large),Set,.1f).IsEmpty() && Edge->LastStep.bDiscontinuity,TEXT("teleport"));
    Edge->BeginSwing(A,{});
    Expect(Edge->AdvanceSwing(B,Set,.1f).IsEmpty() && Edge->LastStep.Reseeded==4,TEXT("no retroactive sweep"));
    Edge->bTestCover=true;
    const V Origin(-340,0,113);
    const auto Behind=Sphere(Origin+V(160,0,0),8,Targets[3]);
    Edge->BeginSwing(Swing(-34,Origin),{Behind});
    Expect(Edge->AdvanceSwing(Swing(34,Origin),{Behind},.1f).IsEmpty() && Edge->LastStep.Occluded==1,TEXT("cover"));
    const V Open=Origin+V(0,225,0);
    const auto Exposed=Sphere(Open+V(160,0,0),8,Targets[3]);
    Edge->BeginSwing(Swing(-34,Open),{Exposed});
    Expect(Edge->AdvanceSwing(Swing(34,Open),{Exposed},.1f).Num()==1,TEXT("no cover"));
    UCapsuleComponent* Shape=NewObject<UCapsuleComponent>(Targets[4]);
    Shape->InitCapsuleSize(18,66);
    Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shape->RegisterComponent();
    Shape->SetWorldLocationAndRotation(Large,FRotator(18,51,62));
    const auto Body=Edge->ReadCapsule(Shape,TEXT("chest"));
    Expect(Body.Target==Targets[4] && FMath::Abs((Body.A-Body.B).Size()-96)<.01 && ((Body.A+Body.B)*.5-Large).IsNearlyZero(.01),TEXT("read capsule"));
    Shape->SetWorldLocationAndRotation(V(134,0,112),FRotator::ZeroRotator);
    auto MakeMarker=[&](FVector P)
    {
        USceneComponent* Marker=NewObject<USceneComponent>(this);
        Marker->RegisterComponent();
        Marker->SetWorldLocation(P);
        return Marker;
    };
    const FArcBladePose FirstBlade=Swing(-56,Up(112)),LastBlade=Swing(56,Up(112));
    auto* Grip=MakeMarker(FirstBlade.Base);
    auto* Point=MakeMarker(FirstBlade.Tip);
    auto* Center=MakeMarker(FirstBlade.Anchor);
    Expect(Edge->BeginMarkerSwing(Grip,Point,{Shape},Center),TEXT("begin markers"));
    Grip->SetWorldLocation(LastBlade.Base);
    Point->SetWorldLocation(LastBlade.Tip);
    const auto Received=Edge->AdvanceMarkerSwing({Shape},.08f);
    Expect(Received.Num()==1 && Received[0].Target==Targets[4] && Received[0].Slot==Shape->GetFName(),TEXT("marker and capsule integration"));
    Point->DestroyComponent();
    Expect(Edge->AdvanceMarkerSwing({Shape},.08f).IsEmpty() && !Edge->bActive,TEXT("invalidated marker cancels"));
    Grip->DestroyComponent();
    Center->SetWorldLocationAndRotation(V(802,220,115),FRotator(-13,0,0));
    auto* Cam=Camera->GetCameraComponent();
    Expect(!Sight->FollowCamera(Cam,Cam,false),TEXT("camera feedback loop rejected"));
    Expect(Sight->FollowCamera(Cam,Center,false) && Sight->IsComponentTickEnabled(),TEXT("follow binding"));
    Sight->TickComponent(.016f,LEVELTICK_All,&Sight->PrimaryComponentTick);
    Expect(!Sight->FollowView.bUnsafe && FMath::Abs((Cam->GetComponentLocation()-Center->GetComponentLocation()).Size()-430.)<.01,TEXT("follow camera transform"));
    Sight->StopFollowing();
    Expect(!Sight->IsComponentTickEnabled(),TEXT("follow disabled"));
    Center->DestroyComponent();
    Shape->DestroyComponent();
    FArcBladePose Missing;
    Expect(!Edge->ReadBlade(Door,TEXT("bad"),TEXT("missing"),Missing),TEXT("missing sockets"));
    Edge->EndSwing();

    // Known geometry: 121 angles x 3 legal radii, plus two rows of definite misses.
    // Compare an instantaneous segment, nine point-to-point chords, and the swept arc.
    FString Cases=TEXT("hz,angle,range,expected,pose,chords,arc,unresolved,checks\n");
    for(int Hz:{10,15,30,60,120})
    {
        int32 TP=0,FP=0,FN=0,Naive=0,Chord=0,Unresolved=0;
        for(int Angle=-60;Angle<=60;++Angle) for(int Range:{36,80,142,181,205})
        {
            const auto Sample=Sphere(Polar(FMath::DegreesToRadians(double(Angle)),Range),6);
            const bool Inside=Range>=60 && Range<=182;
            bool Posed=false,Linear=false,Continuous=false;
            int32 Cost=0,Capped=0;
            FArcBladePose Before=Swing(-76);
            for(int Step=1;;++Step)
            {
                const double T=FMath::Min(1.,Step*7.5/Hz);
                const FArcBladePose After=Swing(-76+152*T);
                auto Over=[&](V L,V R){return FMath::PointDistToSegment(Sample.A,L,R)<=9.;};
                Posed|=Over(Before.Base,Before.Tip) || Over(After.Base,After.Tip);
                for(int I=0;I<=8;++I)
                    Linear|=Over(FMath::Lerp(Before.Base,Before.Tip,I/8.),FMath::Lerp(After.Base,After.Tip,I/8.));
                const ER Result=Pair(Before,After,Sample,Sample);
                Capped+=int(Result==ER::BudgetExceeded || Result==ER::InvalidPose);
                Cost+=Checks;
                Continuous|=Result==ER::Contact;
                if(T>=1) break;
                Before=After;
            }
            TP+=int(Inside && Continuous);
            FN+=int(Inside && !Continuous);
            FP+=int(!Inside && Continuous);
            Naive+=int(Inside && Posed);
            Chord+=int(Inside && Linear);
            Unresolved+=Capped;
            Cases+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),Hz,Angle,Range,int(Inside),int(Posed),int(Linear),int(Continuous),Capped,Cost);
        }
        UE_LOG(LogTemp,Display,TEXT("ARCLANE_EDGE hz=%d tp=%d fp=%d fn=%d pose=%d chords=%d unresolved=%d"),Hz,TP,FP,FN,Naive,Chord,Unresolved);
        Expect(!FP && !FN && !Unresolved,TEXT("known fan classification"));
    }
    Save(TEXT("edge.csv"),Cases);

    FRandomStream Random(902010);
    FString Fuzz=TEXT("case,ref_min_cm,ref_t,arc_t,arc_gap_cm,status,checks\n");
    int32 FalseHit=0,Missed=0,Budget=0,TrueHits=0;
    for(int I=0;I<1440;++I)
    {
        const V First=V(11,-45,27), Last=V(Random.FRandRange(-73,128),Random.FRandRange(-97,127),Random.FRandRange(-65,86));
        const FQuat Orient=FRotator(Random.FRandRange(-80,80),Random.FRandRange(-180,180),Random.FRandRange(-180,180)).Quaternion();
        const double From=Random.FRandRange(-81,12), Span=Random.FRandRange(2,163);
        auto Pose=[&](double T)
        {
            auto P=Swing(From+Span*T);
            P.Anchor=FMath::Lerp(First,Last,T);
            P.Base=Orient.RotateVector(P.Base)+P.Anchor;
            P.Tip=Orient.RotateVector(P.Tip)+P.Anchor;
            return P;
        };
        const auto Ref=Pose(Random.FRand());
        const V RefCenter=FMath::Lerp(Ref.Base,Ref.Tip,Random.FRandRange(-.22f,1.4f));
        const V Shift=Random.VRand()*Random.FRandRange(0,61);
        const V Drift=Random.VRand()*Random.FRandRange(0,119);
        const float R=Random.FRandRange(2,28);
        auto Before=Sphere(RefCenter+Shift-Drift,R);
        auto After=Sphere(RefCenter+Shift+Drift,R);
        if (I>=960)
        {
            Before.B+=Random.VRand()*Random.FRandRange(38,145);
            After.B=Before.B+Drift*2.+Random.VRand()*Random.FRandRange(5,85);
            After.Radius=Random.FRandRange(3,25);
        }
        auto ReferenceGap=[&](const FArcBladePose& P,double T)
        {
            const V A0=FMath::Lerp(Before.A,After.A,T),B0=FMath::Lerp(Before.B,After.B,T);
            const double Thickness=3.+FMath::Lerp(double(Before.Radius),double(After.Radius),T);
            if(I<960) return FMath::PointDistToSegment(A0,P.Base,P.Tip)-Thickness;
            V OnBlade,OnTarget;
            FMath::SegmentDistToSegmentSafe(P.Base,P.Tip,A0,B0,OnBlade,OnTarget);
            return (OnBlade-OnTarget).Size()-Thickness;
        };
        double Earliest=-1,MinD=1.e9;
        // Reference trajectories use explicit rotation in a randomized plane, 8193 samples.
        for(int J=0;J<=8192;++J)
        {
            const double T=J/8192.;
            const auto P=Pose(T);
            const double Gap=ReferenceGap(P,T);
            if(Gap<=0 && Earliest<0) Earliest=T;
            MinD=FMath::Min(MinD,Gap);
        }
        const auto Result=Pair(Pose(0.),Pose(1.),Before,After);
        const bool Found=Result==ER::Contact;
        Budget+=int(Result==ER::BudgetExceeded || Result==ER::InvalidPose);
        FalseHit+=int(Found && MinD>.11);
        Missed+=int(!Found && Earliest>=0);
        TrueHits+=int(Earliest>=0);
        if(Found)
        {
            const auto P=Pose(Hit.Fraction);
            const double D=ReferenceGap(P,Hit.Fraction);
            Expect(D<=Edge->ToleranceCm+.001 && FMath::Abs(D-Hit.SeparationCm)<.001,TEXT("contact location at returned time"));
        }
        Fuzz+=FString::Printf(TEXT("%d,%.5f,%.7f,%.7f,%.6f,%d,%d\n"),I,MinD,Earliest,Found?double(Hit.Fraction):-1.,Hit.SeparationCm,int(Result),Checks);
    }
    UE_LOG(LogTemp,Display,TEXT("ARCLANE_FUZZ refHits=%d missed=%d outside=%d capped=%d"),TrueHits,Missed,FalseHit,Budget);
    Expect(!FalseHit && !Missed && !Budget,TEXT("moving target reference"));
    Save(TEXT("moving.csv"),Fuzz);

    FString Times=TEXT("bodies,iteration,window_us,checks,contacts,unresolved\n");
    for(int Num:{8,32,128})
    {
        TArray<FArcHurtBody> Victims;
        TArray<AActor*> Temp;
        for(int J=0;J<Num;++J)
        {
            AActor* Actor=GetWorld()->SpawnActor<AActor>();
            Temp.Add(Actor);
            auto H=Sphere(Polar(Tau*J/Num,105+J%5*45)+Up(122),16,Actor);
            H.A.Z-=48;
            H.B.Z+=48;
            Victims.Add(H);
        }
        const auto P=Swing(-49,Up(122)), Q=Swing(15,Up(122));
        for(int J=-32;J<512;++J)
        {
            const double Start=Microseconds();
            Edge->BeginSwing(P,Victims);
            const auto Results=Edge->AdvanceSwing(Q,Victims,1.f/30);
            Edge->EndSwing();
            const double Elapsed=Microseconds()-Start;
            if(J>=0) Times+=FString::Printf(TEXT("%d,%d,%.3f,%d,%d,%d\n"),Num,J,Elapsed,Edge->LastStep.DistanceChecks,Results.Num(),Edge->LastStep.Unresolved);
        }
        for(AActor* Actor:Temp) Actor->Destroy();
    }
    Save(TEXT("cost.csv"),Times);
    SwitchTo(3);
    for(int I=0;I<88;++I) Animate(1.f/60);
    Expect(Count==3 && Samples==1,TEXT("showcase 15Hz hit count"));
    UE_LOG(LogTemp,Display,TEXT("ARCLANE_CHECKS assertions=%d failures=%d"),Assertions,Failures);
    return Failures==0;
}
