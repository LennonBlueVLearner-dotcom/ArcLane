#include "ArcLaneMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

using namespace Court;

namespace
{
constexpr double Windup = .14, Travel = .13333333333333333, Recover = .28;
const V Park(-824,0,170);
}

AArcLaneMode::AArcLaneMode()
{
    DefaultPawnClass=nullptr;
    HUDClass=ALaneHUD::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    Sight=CreateDefaultSubobject<UArcSightComponent>(TEXT("ArcSight"));
    Edge=CreateDefaultSubobject<UArcEdgeComponent>(TEXT("ArcEdge"));
}

void AArcLaneMode::StartPlay()
{
    Super::StartPlay();
    const TCHAR* Cmd=FCommandLine::Get();
    bTest=FParse::Param(Cmd,TEXT("LaneTest"));
    bShots=FParse::Param(Cmd,TEXT("LaneShots"));
    bRecord=FParse::Param(Cmd,TEXT("LaneRecord"));
    bInitialNative=FParse::Param(Cmd,TEXT("LaneNative"));
    bNative=bInitialNative;
    if (bShots || bRecord || bTest)
    {
        CaptureDir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ArcLane")/
            (bTest?TEXT("Test"):(bRecord ? (bNative?TEXT("ReelNative"):TEXT("Reel")): (bNative?TEXT("Native"):TEXT("Shots")))));
        IFileManager::Get().MakeDirectory(*CaptureDir,true);
    }
    Native=NewObject<USpringArmComponent>(this);
    Native->TargetArmLength=Sight->ArmLength;
    Native->ProbeSize=Sight->Radius;
    Native->bDoCollisionTest=true;
    Native->bUsePawnControlRotation=false;
    Native->RegisterComponent();
    Native->SetComponentTickEnabled(false);
    Native->SetAbsolute(true,true,true);

    Camera=GetWorld()->SpawnActor<ACameraActor>();
    Camera->GetCameraComponent()->bConstrainAspectRatio=false;
    Camera->GetCameraComponent()->SetFieldOfView(76);
    if(APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {
        PC->bAutoManageActiveCameraTarget=false;
        PC->SetViewTarget(Camera);
    }
    for(int I=0;I<5;++I)
    {
        AActor* Actor=GetWorld()->SpawnActor<AActor>();
        USceneComponent* Root=NewObject<USceneComponent>(Actor);
        Actor->SetRootComponent(Root);
        Root->RegisterComponent();
        Targets.Add(Actor);
    }
    BuildWorld();
    if(!bReady) return;
    SwitchTo(1);
    UE_LOG(LogTemp,Display,TEXT("ARCLANE_START test=%d shots=%d record=%d walls=%d"),bTest,bShots,bRecord,Walls.Num());
}

void AArcLaneMode::BuildWorld()
{
    AActor* Stage=GetWorld()->SpawnActor<AActor>();
    USceneComponent* Origin=NewObject<USceneComponent>(Stage);
    Stage->SetRootComponent(Origin);
    Origin->RegisterComponent();
    auto Box=[&](V P,V Extent)
    {
        UBoxComponent* Part=NewObject<UBoxComponent>(Stage);
        Part->SetupAttachment(Origin);
        Part->InitBoxExtent(Extent);
        Part->SetRelativeLocation(P);
        Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Part->SetCollisionResponseToAllChannels(ECR_Ignore);
        Part->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
        Part->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Part->SetGenerateOverlapEvents(false);
        Part->RegisterComponent();
        return Part;
    };
    FBrush Scene;
    Landscape(Scene,Walls);
    for (const FPiece& B:Walls) Box(B.Center,B.Half);
    Box(V(0,0,-35),V(1600,1200,35));
    Door=Box(Park,V(20,108,154));
    if(!bTest)
    {
        UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ArcLane/M_Ink.M_Ink"));
        if (!Mat)
        {
            UE_LOG(LogTemp,Error,TEXT("ARCLANE_NO_MATERIAL"));
            Finish(false);
            return;
        }
        auto NewMesh=[&](USceneComponent* Parent)
        {
            UProceduralMeshComponent* Mesh=NewObject<UProceduralMeshComponent>(Stage);
            Mesh->SetupAttachment(Parent);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCastShadow(false);
            Mesh->RegisterComponent();
            Mesh->SetMaterial(0,Mat);
            return Mesh;
        };
        Scene.Submit(NewMesh(Origin));
        FBrush Gate;
        SlidingGate(Gate);
        Gate.Submit(NewMesh(Door));
        LiveMesh=NewMesh(Origin);
    }
    bReady=true;
}

void AArcLaneMode::SwitchTo(int32 NewMode)
{
    Mode=NewMode;
    Time=Dash=NextSwing=HalfLife=0;
    Count=Total=Marked=Sampled=Samples=0;
    Attack=-1;
    Lock=-1;
    Velocity=V::ZeroVector;
    Hero=FFigure();
    Hero.Foot=V(215,-82,0);
    Desired=FRotator(-15,-22,0);
    Door->SetWorldLocation(Park);
    Guards.Reset();
    Sparks.Reset();
    Edge->EndSwing();
    Sight->ResetView();
    auto Guard=[&](V P,bool Shield=false)
    {
        FFigure F;
        F.Index=Guards.Num();
        F.Foot=P;
        F.Yaw=Tau/2;
        F.bEnemy=true;
        F.bShield=Shield;
        Guards.Add(F);
    };
    if (Mode==1)
    {
        Guard(V(395,-104,0)); Guard(V(612,108,0)); Guard(V(793,-218,0),true);
        Guard(V(101,340,0)); Guard(V(-489,-138,0));
    }
    else if (Mode==3)
    {
        Hero.Foot=V(377,-10,0);
        for (int I=1;I>=-1;--I)
            Guard(Hero.Foot+Polar(FMath::DegreesToRadians(38.*I),156));
        Desired=FRotator(-49,-14,0);
    }
    else
    {
        V Gate;
        Hero.Foot=Path(Mode,0,Desired,Gate);
        Door->SetWorldLocation(Gate);
        Guard(Hero.Foot+V(410,0,0));
    }
}

// Tests and real-time playback share the identical pivot paths.
FVector AArcLaneMode::Path(int32 Trial,double T,FRotator& Rot,FVector& Gate)
{
    T=FMath::Fmod(T,6.);
    Gate=Park;
    Rot=FRotator(-13,0,0);
    const double Wave=.5+.5*FMath::Cos(Tau*T/6);
    switch(Trial)
    {
    case 2: return V(10,324*Wave,0);                         // approach, turn, retreat
    case 4: Gate=V(-824,285*FMath::Cos(Tau*T/6),155); return V(-543,0,0);
    case 5: return V(55,423*FMath::Cos(Tau*T/6),0);          // cross to the opposite side
    case 6: return V(687,481+508*Wave,0);                   // low screen
    case 7: Rot.Yaw=175*FMath::Sin(Tau*T/6); return V(-534,-535,0);
    case 8: return V(-540,330+365*Wave,0);                  // continuous wall
    case 9: return V(802,140+162*Wave,0);                   // clear space
    default:return V::ZeroVector;
    }
}

void AArcLaneMode::Input(float Dt)
{
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!PC) return;
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
    auto Down=[&](FKey K){return PC->IsInputKeyDown(K);};
    if(Key(EKeys::One)) SwitchTo(1);
    if(Key(EKeys::Two)) SwitchTo(2);
    if(Key(EKeys::Three)) SwitchTo(3);
    if(Key(EKeys::Four)) SwitchTo(4);
    if(Key(EKeys::Five)) SwitchTo(5);
    if(Key(EKeys::Six)) SwitchTo(6);
    if(Key(EKeys::Seven)) SwitchTo(7);
    if(Key(EKeys::R)) SwitchTo(Mode);
    if(Key(EKeys::C)) bNative=!bNative;
    if(Key(EKeys::B)) {bDiscrete=!bDiscrete; SwitchTo(Mode);}
    if(Key(EKeys::H)) bHud=!bHud;
    if(Key(EKeys::Escape) && !GIsEditor) {FPlatformMisc::RequestExit(false); return;}
    if(Mode!=1) return;
    if(Key(EKeys::Tab) || Key(EKeys::RightMouseButton))
    {
        if(Lock>=0) Lock=-1;
        else
        {
            double Best=DBL_MAX;
            for(int I=0;I<Guards.Num();++I)
            {
                const V D=Guards[I].Foot-Hero.Foot;
                const double Score=D.Size()-170.*(D.GetSafeNormal()|Desired.Vector());
                if(Score<Best){Best=Score;Lock=I;}
            }
        }
    }
    float DX=0,DY=0;
    PC->GetInputMouseDelta(DX,DY);
    if(Lock<0) Desired.Yaw=FRotator::NormalizeAxis(Desired.Yaw+DX*.14+110*Dt*(Down(EKeys::Right)-Down(EKeys::Left)));
    else Desired.Yaw=FMath::FixedTurn(Desired.Yaw,(Guards[Lock].Foot-Hero.Foot).Rotation().Yaw,230.*Dt);
    Desired.Pitch=FMath::Clamp(Desired.Pitch-DY*.14+70*Dt*(Down(EKeys::Up)-Down(EKeys::Down)),-57.,14.);
    const V Forward=Polar(FMath::DegreesToRadians(Desired.Yaw)), Right=Up(1)^Forward;
    const V Dir=(Forward*(Down(EKeys::W)-Down(EKeys::S))+Right*(Down(EKeys::D)-Down(EKeys::A))).GetSafeNormal();
    if(Key(EKeys::SpaceBar) && Dash<=0){Dash=.58;DashDir=Dir.IsNearlyZero()?Forward:Dir;}
    if(Key(EKeys::LeftMouseButton) || Key(EKeys::F) || Down(EKeys::LeftMouseButton))
    {
        if(Attack<0){Attack=0; Hero.Yaw=FMath::DegreesToRadians(Desired.Yaw);}
    }
    if(Attack<0)
    {
        if(Lock>=0) Hero.Yaw=FMath::DegreesToRadians(Desired.Yaw);
        else if(!Dir.IsNearlyZero()) Hero.Yaw=FMath::Atan2(Dir.Y,Dir.X);
    }
    // Resolve motion against the same boxes as the camera. Axis separation lets the player slide.
    const V Start=Hero.Foot;
    const V Step=(Dash>.40 ? DashDir*1130. : Dir*(Attack<0?398.:101.))*Dt;
    const int32 N=FMath::Max(1,FMath::CeilToInt(Step.Size()/12.));
    for(int32 J=0;J<N;++J) for(int Axis=0;Axis<2;++Axis)
    {
        V P=Hero.Foot;
        P[Axis]+=Step[Axis]/N;
        bool Clear=FMath::Abs(P.X)<1490 && FMath::Abs(P.Y)<1080;
        for(const FPiece& W:Walls)
            if(W.Center.Z-W.Half.Z<185 && FMath::Abs(P.X-W.Center.X)<W.Half.X+32 &&
                FMath::Abs(P.Y-W.Center.Y)<W.Half.Y+32){Clear=false; break;}
        if(FMath::Abs(P.X-Park.X)<52 && FMath::Abs(P.Y)<140) Clear=false;
        for(const FFigure& F:Guards) if((F.Foot-P).SizeSquared()<53.*53.) Clear=false;
        if(Clear) Hero.Foot=P;
    }
    Dash-=Dt;
    Velocity=(Hero.Foot-Start)/FMath::Max(Dt,.00001f);
}

void AArcLaneMode::Animate(float Dt)
{
    Time+=Dt;
    if(Mode!=1 && Mode!=3)
    {
        V Gate;
        const V Old=Hero.Foot;
        Hero.Foot=Path(Mode,Time,Desired,Gate);
        Velocity=(Hero.Foot-Old)/Dt;
        Door->SetWorldLocation(Gate);
        Hero.Yaw=FMath::DegreesToRadians(Desired.Yaw);
        Guards[0].Foot=Hero.Foot+Desired.Vector().GetSafeNormal2D()*410;
    }
    if (Mode==1)
    {
        Guards[1].Foot.Y=108+82*FMath::Sin(Time*1.65);
        if(bRecord || bShots)
        {
            Desired.Yaw=-41+23*FMath::Sin(Time*1.1);
            Desired.Pitch=-15+4*FMath::Sin(Time*1.5);
            if(Time>=NextSwing && Attack<0){Attack=0;NextSwing=Time+1.47;}
        }
    }
    Hero.Stride+=Velocity.Size()*Dt*.034;
    Hero.Move=FMath::Min(1.,Velocity.Size()*.0034);
    Bodies.Reset();
    for(int I=0;I<Guards.Num();++I)
    {
        auto& F=Guards[I];
        const V Look=Hero.Foot-F.Foot;
        F.Yaw=FMath::Atan2(Look.Y,Look.X);
        F.Flinch=FMath::Max(0.,F.Flinch-Dt*(Mode==3?1.7:4.8));
        Targets[I]->SetActorLocation(F.Foot+Up(109));
        FArcHurtBody Body;
        Body.A=F.Foot+Up(35); Body.B=F.Foot+Up(146);
        Body.Radius=23;
        Body.Target=Targets[I];
        Body.Slot=TEXT("Body");
        Bodies.Add(Body);
        if (F.bShield)
        {
            Body.A=Body.B=F.Foot+Up(111)+Polar(F.Yaw,51);
            Body.Radius=40; Body.bStopsBlade=true; Body.Slot=TEXT("Guard");
            Bodies.Add(Body);
        }
    }
    for(auto& S:Sparks) S.Age+=Dt*(Mode==3?.26:1.);
    Sparks.RemoveAll([](const FBurst& S){return S.Age>.37;});
    Combat(Dt);
}

void AArcLaneMode::Combat(float Dt)
{
    if(Mode==3 && Attack<0 && Time>=NextSwing){Attack=0;NextSwing=Time+3.25;}
    if(Attack<0) return;
    const double Prev=Attack;
    Attack+=Dt*(Mode==3?.20:1.);
    Hero.Swing=Attack<Windup? Attack/Windup-1 : (Attack<Windup+Travel ?
        (Attack-Windup)/Travel : 1.+(Attack-Windup-Travel)/Recover);
    auto PoseAt=[&](double T){FFigure Copy=Hero; Copy.Swing=T; return Blade(Copy);};
    if (Prev<Windup && Attack>=Windup)
    {
        Count=Samples=Marked=Sampled=0;
        Edge->BeginSwing(PoseAt(0),Bodies);
    }
    if (Attack>=Windup && Prev<Windup+Travel)
    {
        auto Evaluate=[&](double T,double Interval)
        {
            const FArcBladePose Pose=PoseAt(T);
            const auto Hits=Edge->AdvanceSwing(Pose,Bodies,Interval);
            auto Feedback=[&](int I,V Point,bool Block){
                Guards[I].Flinch=1.;
                Sparks.Add({Point,0.,Block});
            };
            if(!bDiscrete)
            {
                for(const FArcContact& H:Hits)
                {
                    const int I=Targets.IndexOfByKey(H.Target);
                    if(I==INDEX_NONE) continue;
                    if(!H.bBlocked){++Count; ++Total; Marked|=1<<I;}
                    Feedback(I,H.Point,H.bBlocked);
                }
            }
            else
            {
                Count+=Hits.FilterByPredicate([](const FArcContact& H){return !H.bBlocked;}).Num();
            }
            for(int I=0;I<Guards.Num();++I)
            {
                if(Sampled&(1<<I)) continue;
                const V A=Guards[I].Foot+Up(35),B=Guards[I].Foot+Up(146);
                V P,Q;
                FMath::SegmentDistToSegmentSafe(Pose.Base,Pose.Tip,A,B,P,Q);
                if((P-Q).Size()>23.+Edge->BladeRadius) continue;
                ++Samples; Sampled|=1<<I;
                if(bDiscrete){++Total; Feedback(I,P,false);}
            }
        };
        const double T0=FMath::Max(0.,(Prev-Windup)/Travel);
        const double T1=FMath::Min(1.,(Attack-Windup)/Travel);
        if(Prev<Windup) Evaluate(0.,0.);
        if(Mode==3)
        {
            for(double T:{.5,1.}) if(T0<T && T1>=T) Evaluate(T,Travel*.5);
        }
        else Evaluate(T1,(T1-T0)*Travel);
        if(T1>=1.)
        {
            UE_LOG(LogTemp,Display,TEXT("ARCLANE_SWING mode=%d continuous=%d sampled=%d"),Mode,Count,Samples);
            Edge->EndSwing();
        }
    }
    if(Attack>=Windup+Travel+Recover){Attack=-1; Hero.Swing=-1;}
}

FVector AArcLaneMode::NativeEye(FVector Pivot,FRotator Direction,float Dt)
{
    Native->SetWorldLocationAndRotation(Pivot,Direction);
    Native->TickComponent(Dt,LEVELTICK_All,&Native->PrimaryComponentTick);
    return Native->GetSocketLocation(USpringArmComponent::SocketName);
}

void AArcLaneMode::UpdateCamera(float Dt)
{
    const V Pivot=Hero.Foot+Up(Mode==3?101:115)+(Mode==3 ? V(70,0,0) : V::ZeroVector);
    View=Sight->SolveView(Pivot,Desired,Velocity,Dt,Lock>=0?Targets[Lock].Get():nullptr);
    if(bNative)
    {
        View.Location=NativeEye(Pivot,Desired,Dt);
        View.Rotation=Desired;
        View.Distance=(Pivot-View.Location).Size();
        View.Queries=1;
    }
    Camera->SetActorLocationAndRotation(View.Location,View.Rotation);
    Camera->GetCameraComponent()->SetFieldOfView(Mode==3 ? 74 : 76);
}

void AArcLaneMode::DrawWorld()
{
    FBrush Characters;
    // Sample-only escape for a close-up against a wall. The plugin never changes visibility.
    if (View.Distance>82 && !View.bUnsafe) Fighter(Characters,Hero,Time);
    for(const FFigure& F:Guards) Fighter(Characters,F,Time);
    Particles(Characters,Time,Sparks);
    if(Mode==3)
    {
        const V O=Hero.Foot+Up(2.);
        const C Mark=Ink(0xffda91);
        Characters.Ring(O,182,3,Mark,80,FMath::DegreesToRadians(152.),FMath::DegreesToRadians(-76.));
        for(double T:{-76.,0.,76.})
        {
            const V D=Polar(FMath::DegreesToRadians(T));
            Characters.Rod(O+D*60,O+D*185,1.8,1.8,Mark,5);
        }
    }
    for(int I=0;I<Guards.Num();++I)
    {
        if (Mode!=3 && Lock!=I) continue;
        const bool LitUp=((bDiscrete?Sampled:Marked)&(1<<I))!=0;
        Characters.Ring(Guards[I].Foot+Up(2.3),47,5,Ink(LitUp ? 0x64fff4 : 0xff9750),32);
    }
    Characters.Submit(LiveMesh);
}

void AArcLaneMode::Capture()
{
    int Index=Frame-90;
    if(Index<0) return;
    if(bRecord)
    {
        if(Index>=780){if(Index>793) Finish(true);return;}
        if(Index%2) return;
        FScreenshotRequest::RequestScreenshot(CaptureDir/FString::Printf(TEXT("f%04d.png"),Index/2),false,false);
    }
    else
    {
        static const int Frames[]={101,104,144,300,361,394,530,560,575,615,709,780,812};
        for(int F:Frames) if(Frame==F)
            FScreenshotRequest::RequestScreenshot(CaptureDir/FString::Printf(TEXT("frame%03d.png"),Frame),bHud,false);
        if(Frame>833) Finish(true);
    }
}

void AArcLaneMode::TestPlayerInput()
{
    // Only inject into this demo's own controller in an explicit -LaneTest process.
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!PC) {++InputFailures;return;}
    auto Key=[&](FKey K,bool Pressed){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Pressed?IE_Pressed:IE_Released,Pressed?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Check=[&](bool Ok,const TCHAR* Name)
    {
        if(!Ok)
        {
            ++InputFailures;
            UE_LOG(LogTemp,Error,TEXT("ARCLANE_INPUT_FAIL %s"),Name);
        }
    };
    Input(1.f/60);
    Animate(1.f/60);
    UpdateCamera(1.f/60);
    switch(Frame)
    {
    case 3: Key(EKeys::W,true); Key(EKeys::LeftMouseButton,true); break;
    case 7:
        Check(Hero.Foot.X>215 && Attack>0,TEXT("move and attack"));
        Key(EKeys::W,false); Key(EKeys::LeftMouseButton,false); break;
    case 24:
        Check(Total>0,TEXT("land hit"));
        Key(EKeys::Tab,true); Key(EKeys::SpaceBar,true); break;
    case 26: Key(EKeys::Tab,false); Key(EKeys::SpaceBar,false); break;
    case 28:
        Check(Lock>=0 && Dash>0,TEXT("lock and dash"));
        Key(EKeys::Two,true); Key(EKeys::C,true); break;
    case 30: Key(EKeys::Two,false); Key(EKeys::C,false); break;
    case 32:
        Check(Mode==2 && bNative,TEXT("native comparison"));
        Key(EKeys::Three,true); Key(EKeys::B,true); break;
    case 34: Key(EKeys::Three,false);Key(EKeys::B,false);break;
    case 36:
        Check(Mode==3 && bDiscrete,TEXT("frame comparison"));
        bNative=bDiscrete=false;
        SwitchTo(1);
        UE_LOG(LogTemp,Display,TEXT("ARCLANE_INPUT failures=%d"),InputFailures);
        break;
    }
}

void AArcLaneMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!bReady || DeltaSeconds<=0) return;
    ++Frame;
    if(bTest)
    {
        if(Frame<=36) TestPlayerInput();
        if(Frame==37) Finish(RunChecks() && InputFailures==0);
        return;
    }
    const float Dt=(bShots||bRecord)?(1.f/60.f):FMath::Clamp(DeltaSeconds,.0001f,.08f);
    if(bShots||bRecord)
    {
        if(Frame==90){SwitchTo(1); bHud=bRecord;}
        if(Frame==211){SwitchTo(2); bHud=true;}
        if(Frame==491){SwitchTo(3); bDiscrete=bInitialNative;}
        if(Frame==689){SwitchTo(4);}
        if(bRecord) bHud=false;
    }
    else Input(Dt);
    Animate(Dt);
    UpdateCamera(Dt);
    DrawWorld();
    if(bShots||bRecord) Capture();
}

void AArcLaneMode::Finish(bool Ok)
{
    bReady=false;
    if(Ok) { UE_LOG(LogTemp,Display,TEXT("ARCLANE_DONE")); }
    else { UE_LOG(LogTemp,Error,TEXT("ARCLANE_FAILED")); }
    if(bShots || bTest || bRecord) FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
}
