#include "ArcStress.h"

#include "ArcEdgeComponent.h"
#include "ArcSightComponent.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
using V=FVector;

// Known swept sectors. The reference sees the entire authored motion, not just its endpoints.
static V Ray(double Degrees)
{
    const double R=FMath::DegreesToRadians(Degrees);
    return V(FMath::Cos(R),FMath::Sin(R),0);
}
static bool Sector(double Angle, double Radius, double Half)
{
    if (FMath::Abs(Angle)<=Half) return Radius>=51. && Radius<=191.;
    const V P=Ray(Angle)*Radius;
    const V L=Ray(-Half),R=Ray(Half);
    return FMath::Min(FMath::PointDistToSegment(P,L*60,L*182), FMath::PointDistToSegment(P,R*60,R*182))<=9.;
}
static double Heading(int32 Move,double T)
{
    if(Move==0) return -75+150*T;
    if(Move==1)
    {
        // A missed change of direction inside a frame, with ease in / ease out.
        const double X=T<=.35 ? T/.35 : (1-T)/.65;
        return -60+120*X*X*(3.-2.*X);
    }
    return -45.+360.*T;
}
static bool SweepStudy(const FString& Dir)
{
    UArcEdgeComponent* Edge=NewObject<UArcEdgeComponent>();
    FString Csv=TEXT("motion,model,schedule,segments,targets,expected,tp,fn,fp,tn,invalid,unresolved,max_checks\n");
    bool Passed=true;
    int Trials=0;
    for(int Move=0;Move<3;++Move)
    for(int Center=1;Center>=0;--Center)
    for(int N:{1,2,3,4,6,12,24,-1})
    {
        if(!Center && Move!=0) continue;
        const bool Key=N<0;
        if(Key && Move!=1) continue;
        const int Steps=Key?2:N;
        TArray<FArcBladePose> Poses;
        for(int I=0;I<=Steps;++I)
        {
            const double Time=Key && I==1?.35:double(I)/Steps;
            const V Direction=Ray(Heading(Move,Time));
            auto& P=Poses.AddDefaulted_GetRef();
            P.bOrbit=Center!=0;
            P.Base=Direction*60.;
            P.Tip=Direction*182.;
        }
        int Total=0,Truth=0,TP=0,FN=0,FP=0,TN=0,Invalid=0,Budget=0,Peak=0;
        for(int Angle=-180;Angle<180;Angle+=2)
        for(int R:{42,50,65,106,180,190,200})
        {
            ++Total;
            const bool Expected=Sector(Angle,R,Move==0?75.:(Move==1?60.:180.));
            Truth+=int(Expected);
            FArcHurtBody Body;
            Body.A=Body.B=Ray(Angle)*R;
            Body.Radius=6;
            bool Hit=false,Uncertain=false;
            for(int J=1;J<=Steps;++J)
            {
                int Checks=0;
                FArcContact C;
                const auto Status=Edge->TestInterval(Poses[J-1],Poses[J],Body,Body,C,Checks);
                Peak=FMath::Max(Peak,Checks);
                if(Status==EArcTestResult::InvalidPose){++Invalid;Uncertain=true;break;}
                if(Status==EArcTestResult::BudgetExceeded){++Budget;Uncertain=true;break;}
                if(Status==EArcTestResult::Contact){Hit=true;break;}
            }
            if(!Uncertain)
            {
                if(Expected) {if(Hit)++TP;else ++FN;}
                else {if(Hit)++FP;else ++TN;}
            }
        }
        const TCHAR* Label=Move==0?TEXT("fan"):(Move==1?TEXT("reverse"):TEXT("spin"));
        Csv+=FString::Printf(TEXT("%s,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),Label,Center?TEXT("pivot"):TEXT("linear_base"),
            Key?TEXT("turn_key"):TEXT("uniform"),Steps,Total,Truth,TP,FN,FP,TN,Invalid,Budget,Peak);
        ++Trials;
        if((Move==0 && Center) || Key || (Move==2 && Steps>=3))
            Passed&=TP==Truth && FN==0 && FP==0 && Invalid==0 && Budget==0;
        if(Move==2 && Steps==2) Passed&=Invalid==Total;
        if(Move!=0 && Steps==1) Passed&=FN>0;
    }
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_SECTORS trials=%d targets_per_trial=1260 expected_behavior=%d"),Trials,int(Passed));
    return FFileHelper::SaveStringToFile(Csv,*(Dir/TEXT("trajectory.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && Passed;
}

static bool CameraStudy(UWorld* World,const FString& Dir)
{
    AActor* Rig=World->SpawnActor<AActor>();
    AActor* Environment=World->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Environment);
    Environment->SetRootComponent(Root);
    Root->RegisterComponent();
    auto Obstacle=[&](V Point,V Extent,double Angle)
    {
        auto* Box=NewObject<UBoxComponent>(Environment);
        Box->SetupAttachment(Root);
        Box->InitBoxExtent(Extent);
        Box->SetRelativeLocationAndRotation(Point,FRotator(0,Angle,0));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
        Box->SetGenerateOverlapEvents(false);
        Box->RegisterComponent();
        return Box;
    };
    // Mixed slanted posts and low walls beside a path. The pivot itself is always in a clear central strip.
    for(int I=0;I<18;++I)
    {
        const double Sign=I%2?1.:-1.;
        const double X=I*213.-250.,Y=(161+13*(I%4))*Sign,H=I%3?230.:90.;
        Obstacle(V(X,Y,H),V(29+12*(I%4),23,H),Sign*(9+I%3*12));
    }
    const V Center(6000,0,0);
    for(int I=0;I<8;++I)
    {
        const double Angle=I*45.+9;
        const double H=I%3?225.:96.;
        Obstacle(Center+Ray(Angle)*(215.+33.*(I%4))+V(0,0,H),V(22.,32.+8.*(I%4),H),Angle+19.);
    }
    auto* Door=Obstacle(V(8670,240,195),V(18,90,195),0.);
    auto* Native=NewObject<USpringArmComponent>(Rig);
    Native->TargetArmLength=430;
    Native->ProbeSize=16;
    Native->bEnableCameraLag=false;
    Native->bEnableCameraRotationLag=false;
    Native->bDoCollisionTest=true;
    Native->bUsePawnControlRotation=false;
    Native->RegisterComponent();
    Native->SetComponentTickEnabled(false);
    Native->SetAbsolute(true,true,true);
    auto* Sight=NewObject<UArcSightComponent>(Rig);
    Sight->RegisterComponent();
    const auto Shape=FCollisionShape::MakeSphere(15.9f);
    FString Csv=TEXT("scenario,clock,frame,time_s,dt_s,native_cm,sight_cm,native_step,sight_step,cut,unsafe,overlap,blocked,path_blocked,queries\n");
    int Samples=0,Problems=0,Cuts=0;
    for(int Path=0;Path<3;++Path)
    for(int Clock=0;Clock<3;++Clock)
    {
        Sight->ResetView();
        V LastPivot=V::ZeroVector,LastNative=V::ZeroVector,LastSight=V::ZeroVector;
        double T=0;
        for(int Frame=0;;++Frame)
        {
            const double TickCycle[]={1./90.,1./60.,1./34.,1./52.,1./120.,1./42.,1./74.,1./60.};
            double D=1./60.;
            if(Clock==1)D=TickCycle[Frame%UE_ARRAY_COUNT(TickCycle)];
            if(Clock==2 && Frame>0) D=Frame%79==0 ? .145 : (Frame%37==0?.09:1./60.);
            if(Frame){D=FMath::Min(10.-T,D);T+=D;}
            V P(355*T,46*FMath::Sin(1.92*T),115);
            FRotator Look(-13.+4.*FMath::Sin(T),34.*FMath::Sin(2.8*T)+21.*FMath::Sin(1.1*T),0);
            if(Path==1)
            {
                P=Center+V(48*FMath::Sin(2.53*T),38*FMath::Cos(2.*T),115);
                Look=FRotator(-14.+8.*FMath::Sin(1.2*T),120.*T+129.*FMath::Sin(T*1.78),0);
            }
            if(Path==2)
            {
                P=V(9000.,47.*FMath::Sin(T*3.12),115);
                Look=FRotator(-10.,8.*FMath::Sin(T*2.),0);
                Door->SetWorldLocationAndRotation(V(8670.,218.*FMath::Cos(T*2.5),195),FRotator(0,50.*FMath::Sin(T*3.1),0));
            }
            const V Velocity=Frame?(P-LastPivot)/D:V::ZeroVector;
            Native->SetWorldLocationAndRotation(P,Look);
            Native->TickComponent(float(D),LEVELTICK_All,&Native->PrimaryComponentTick);
            const V Original=Native->GetSocketLocation(USpringArmComponent::SocketName);
            const FArcSightView S=Sight->SolveView(P,Look,Velocity,float(D));
            const bool Overlap=World->OverlapBlockingTestByChannel(S.Location,FQuat::Identity,ECC_Camera,Shape);
            const bool Occluded=World->LineTraceTestByChannel(P,S.Location,ECC_Camera);
            const bool Cross=Frame && !S.bCut && !LastSight.Equals(S.Location,.01)
                && World->SweepTestByChannel(LastSight,S.Location,FQuat::Identity,ECC_Camera,Shape);
            if(S.bUnsafe || Overlap || Occluded || Cross || S.Location.ContainsNaN() || S.Rotation.ContainsNaN()) ++Problems;
            if(Frame && S.bCut) ++Cuts;
            ++Samples;
            Csv+=FString::Printf(TEXT("%s,%s,%d,%.7f,%.7f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%d\n"),
                Path==0?TEXT("weave"):(Path==1?TEXT("ring"):TEXT("gate")),
                Clock==0?TEXT("60hz"):(Clock==1?TEXT("mixed"):TEXT("hitch")),Frame,T,Frame?D:0.,
                (Original-P).Size(),S.Distance,Frame?(Original-LastNative).Size():0.,Frame?(S.Location-LastSight).Size():0.,
                int(S.bCut),int(S.bUnsafe),int(Overlap),int(Occluded),int(Cross),S.Queries);
            LastPivot=P;
            LastNative=Original;
            LastSight=S.Location;
            if(T>=10.-1.e-7)break;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_STRESS camera=%d cuts=%d problems=%d"),Samples,Cuts,Problems);
    return FFileHelper::SaveStringToFile(Csv,*(Dir/TEXT("camera-variable.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && Problems==0;
}

// Held-out scenes, generated separately from the three diagnostic paths. The
// player remains in a central clear area. Only movement and camera geometry
// are exercised. There are no targets or interventions during the replay.
static bool FieldStudy(UWorld* World,const FString& Dir)
{
    AActor* Rig=World->SpawnActor<AActor>();
    auto* Native=NewObject<USpringArmComponent>(Rig);
    Native->TargetArmLength=430;
    Native->ProbeSize=16;
    Native->bEnableCameraLag=false;
    Native->bEnableCameraRotationLag=false;
    Native->bDoCollisionTest=true;
    Native->bUsePawnControlRotation=false;
    Native->RegisterComponent();
    Native->SetComponentTickEnabled(false);
    Native->SetAbsolute(true,true,true);
    auto* Sight=NewObject<UArcSightComponent>(Rig);
    Sight->RegisterComponent();
    const auto Shape=FCollisionShape::MakeSphere(15.9f);
    FString Csv=TEXT("scene,frame,time_s,dt_s,native_cm,sight_cm,native_step,sight_step,cut,unsafe,overlap,blocked,path_blocked,queries\n");
    int Problems=0,Total=0;
    for(int Scene=0;Scene<24;++Scene)
    {
        FRandomStream Rand(82416+Scene);
        AActor* Blockers=World->SpawnActor<AActor>();
        auto* Root=NewObject<USceneComponent>(Blockers);
        Blockers->SetRootComponent(Root);
        Root->RegisterComponent();
        const V Center(20000.+1300.*Scene,0,0);
        const int Count=Rand.RandRange(4,11);
        UBoxComponent* Door=nullptr;
        for(int I=0;I<Count;++I)
        {
            auto* Box=NewObject<UBoxComponent>(Blockers);
            Box->SetupAttachment(Root);
            const double Angle=(I*360./Count)+Rand.FRandRange(-18,18);
            const double Range=Rand.FRandRange(205,421);
            const double Height=Rand.FRandRange(70,249);
            const float Bx=Rand.FRandRange(12,39);
            const float By=Rand.FRandRange(28,68);
            const float Turn=Rand.FRandRange(-75,75);
            Box->InitBoxExtent(V(Bx,By,Height));
            Box->SetRelativeLocationAndRotation(Center+Ray(Angle)*Range+V(0,0,Height),FRotator(0,Angle+Turn,0));
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCollisionResponseToAllChannels(ECR_Ignore);
            Box->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
            Box->SetGenerateOverlapEvents(false);
            Box->RegisterComponent();
            if(!I && Scene%2)Door=Box;
        }
        const float Phase=Rand.FRandRange(0,6.28318f);
        const float Speed=Rand.FRandRange(.57f,2.84f);
        const float Amplitude=Rand.FRandRange(40,127);
        const float Pan=Rand.FRandRange(-130,130);
        const float Slide=Rand.FRandRange(1.4f,3.1f);
        Sight->ResetView();
        V PrevPivot=V::ZeroVector,PrevEye=V::ZeroVector,PrevBoom=V::ZeroVector;
        double Time=0.;
        for(int I=0;;++I)
        {
            double Dt=Rand.FRandRange(.009f,.027f);
            if(Scene%4>=2 && I>0 && Rand.FRand()<.022)Dt=Rand.FRandRange(.08f,.15f);
            if(I){Dt=FMath::Min(Dt,8.-Time);Time+=Dt;}
            const V P=Center+V(43*FMath::Sin(1.81*Time+Phase),51*FMath::Cos(2.35*Time),116+10*FMath::Sin(3.4*Time));
            const FRotator Look(-15+9.*FMath::Sin(2.1*Time+Phase),Pan*Time+Amplitude*FMath::Sin(Speed*Time+Phase),0);
            if(Door)
                Door->SetWorldLocationAndRotation(Center+V(265,180*FMath::Cos(Slide*Time+Phase),157),
                    FRotator(0,63.*FMath::Sin(1.7*Time+Phase),0));
            Native->SetWorldLocationAndRotation(P,Look);
            Native->TickComponent(float(Dt),LEVELTICK_All,&Native->PrimaryComponentTick);
            const V Boom=Native->GetSocketLocation(USpringArmComponent::SocketName);
            const auto S=Sight->SolveView(P,Look,I?(P-PrevPivot)/Dt:V::ZeroVector,float(Dt));
            const bool Overlap=World->OverlapBlockingTestByChannel(S.Location,FQuat::Identity,ECC_Camera,Shape);
            const bool Hidden=World->LineTraceTestByChannel(P,S.Location,ECC_Camera);
            const bool Cross=I && !S.bCut && !PrevEye.Equals(S.Location,.01)
                && World->SweepTestByChannel(PrevEye,S.Location,FQuat::Identity,ECC_Camera,Shape);
            if(S.bUnsafe || Overlap || Hidden || Cross || S.Location.ContainsNaN() || S.Rotation.ContainsNaN())++Problems;
            Csv+=FString::Printf(TEXT("%d,%d,%.7f,%.7f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%d\n"),
                Scene,I,Time,I?Dt:0.,(Boom-P).Size(),S.Distance,I?(Boom-PrevBoom).Size():0.,I?(S.Location-PrevEye).Size():0.,
                int(S.bCut),int(S.bUnsafe),int(Overlap),int(Hidden),int(Cross),S.Queries);
            ++Total;
            PrevEye=S.Location;
            PrevPivot=P;
            PrevBoom=Boom;
            if(Time>=8.-1.e-7)break;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_FIELD scenes=24 samples=%d problems=%d"),Total,Problems);
    return FFileHelper::SaveStringToFile(Csv,*(Dir/TEXT("field.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && Problems==0;
}

}

bool RunArcStress()
{
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Studies");
    IFileManager::Get().MakeDirectory(*Dir,true);
    const bool Blades=SweepStudy(Dir);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    const bool Cameras=CameraStudy(World,Dir);
    const bool Field=FieldStudy(World,Dir);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return Blades && Cameras && Field;
}
