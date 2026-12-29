#include "ArcExamplesCommandlet.h"

#include "ArcStress.h"
#include "ArcEdgeComponent.h"
#include "ArcSightComponent.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphNode_Comment.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/Engine.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/FileManager.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/StructOnScope.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, ArcKit, "ArcKit");

UArcExamplesCommandlet::UArcExamplesCommandlet()
{
    IsClient=false;
    IsEditor=true;
    IsServer=false;
    LogToConsole=true;
    ShowErrorCount=true;
}


namespace Kit
{
using K = UEdGraphSchema_K2;
static bool Good = true;

static void Verify(bool Passed,const FString& Message)
{
    if(!Passed)
    {
        Good = false;
        UE_LOG(LogTemp,Error,TEXT("ARCKIT_FAIL %s"),*Message);
    }
}

static void Compile(UBlueprint* BP)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::SkipGarbageCollection);
    Verify(BP->Status==BS_UpToDate || BP->Status==BS_UpToDateWithWarnings,BP->GetName()+TEXT(" compiler"));
}

static UBlueprint* Create(const TCHAR* Name, UClass* Parent)
{
    const FString LongName=FString(TEXT("/Game/ArcLaneExamples/"))+Name;
    UPackage* Pkg=CreatePackage(*LongName);
    UBlueprint* BP=FKismetEditorUtilities::CreateBlueprint(Parent,Pkg,FName(Name),BPTYPE_Normal,
        UBlueprint::StaticClass(),UBlueprintGeneratedClass::StaticClass(),TEXT("ArcKit"));
    FAssetRegistryModule::AssetCreated(BP);
    BP->SetFlags(RF_Public|RF_Standalone);
    return BP;
}

static void Save(UBlueprint* BP)
{
    Compile(BP);
    if(!Good) return;
    UPackage* Pkg=BP->GetOutermost();
    const FString Target=FPackageName::LongPackageNameToFilename(Pkg->GetName(),FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Target),true);
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Standalone|RF_Public;
    Args.SaveFlags=SAVE_NoError;
    Verify(UPackage::SavePackage(Pkg,BP,*Target,Args),TEXT("Saving ")+Target);
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_SAVED %s status=%d"),*BP->GetName(),int32(BP->Status));
}

template<class T>
static USCS_Node* Component(UBlueprint* BP,FName Name,USCS_Node* Parent=nullptr)
{
    USimpleConstructionScript* SCS=BP->SimpleConstructionScript;
    auto* Part=SCS->CreateNode(T::StaticClass(),Name);
    if(Parent) Parent->AddChildNode(Part);
    else SCS->AddNode(Part);
    return Part;
}

template<class T,typename F>
static T* Make(UEdGraph* G,int32 X,int32 Y,F Setup)
{
    FGraphNodeCreator<T> Factory(*G);
    T* N=Factory.CreateNode(false);
    N->NodePosX=X;
    N->NodePosY=Y;
    Setup(N);
    Factory.Finalize();
    return N;
}

static void Note(UEdGraph* G,const TCHAR* Title,int32 Width=1360,int32 Height=540)
{
    Make<UEdGraphNode_Comment>(G,-64,-112,[&](auto* C){
        C->NodeComment=Title;
        C->CommentColor=FLinearColor(.035f,.20f,.16f,1.f);
        C->FontSize=18;
        C->ResizeNode(FVector2f(float(Width),float(Height)));
    });
}

static UK2Node_CallFunction* Call(UEdGraph* G,UClass* Owner,FName Name,int32 X,int32 Y,bool Self=false)
{
    return Make<UK2Node_CallFunction>(G,X,Y,[&](UK2Node_CallFunction* N){
        if(Self) N->FunctionReference.SetSelfMember(Name);
        else N->FunctionReference.SetExternalMember(Name,Owner);
    });
}

static UK2Node_VariableGet* Get(UEdGraph* G,FName Name,int32 X,int32 Y)
{
    return Make<UK2Node_VariableGet>(G,X,Y,[&](auto* N){N->VariableReference.SetSelfMember(Name);});
}

static UEdGraphPin* Pin(UEdGraphNode* N,FName Name,EEdGraphPinDirection Dir)
{
    auto* P=N?N->FindPin(Name,Dir):nullptr;
    Verify(P!=nullptr,TEXT("Missing pin ")+Name.ToString()+TEXT(" on ")+GetNameSafe(N));
    return P;
}

static void Link(UEdGraphPin* Source,UEdGraphPin* Dest)
{
    if(!Source || !Dest) {Verify(false,TEXT("Null connection"));return;}
    if(!Source->LinkedTo.Contains(Dest))
        Verify(GetDefault<K>()->TryCreateConnection(Source,Dest),Source->PinName.ToString()+TEXT(" -> ")+Dest->PinName.ToString());
}

static void Wire(UEdGraphNode* A,FName Out,UEdGraphNode* B,FName In)
{
    Link(Pin(A,Out,EGPD_Output),Pin(B,In,EGPD_Input));
}

static void Then(UEdGraphNode* A,UEdGraphNode* B)
{
    Wire(A,K::PN_Then,B,K::PN_Execute);
}

static void Read(UK2Node_CallFunction* C,FName Member,FName Input,int32 X,int32 Y)
{
    Wire(Get(C->GetGraph(),Member,X,Y),Member,C,Input);
}

struct FGraph
{
    UEdGraph* G;
    UK2Node_EditablePinBase* Start;
    UK2Node_FunctionResult* Return;
    UK2Node_CallFunction* Node;

    FGraph(UBlueprint* BP,FName Name,UClass* Owner,FName Func,FName Field)
    {
        G=FBlueprintEditorUtils::CreateNewGraph(BP,Name,UEdGraph::StaticClass(),K::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph<UFunction>(BP,G,true,nullptr);
        Start=FBlueprintEditorUtils::GetEntryNode(G);
        Return=FBlueprintEditorUtils::FindOrCreateFunctionResultNode(Start);
        Start->NodePosX=0;Start->NodePosY=0;
        Return->NodePosX=952;Return->NodePosY=0;
        Node=Call(G,Owner,Func,480,0);
        Then(Start,Node);
        Then(Node,Return);
        Read(Node,Field,K::PN_Self,256,112);
    }

    void Input(FName TypePin,FName Arg)
    {
        UEdGraphPin* P=Pin(Node,TypePin,EGPD_Input);
        if(!P) return;
        FEdGraphPinType Data=P->PinType;
        Data.bIsConst=false;
        Data.bIsReference=false;
        Link(Start->CreateUserDefinedPin(Arg,Data,EGPD_Output),P);
    }

    void Output(FName Arg)
    {
        UEdGraphPin* P=Pin(Node,K::PN_ReturnValue,EGPD_Output);
        if(P) Link(P,Return->CreateUserDefinedPin(Arg,P->PinType,EGPD_Input));
    }
};


static void Camera()
{
    UBlueprint* BP=Create(TEXT("BP_ArcSightCharacter"),ACharacter::StaticClass());
    auto* Capsule=GetDefault<ACharacter>()->GetCapsuleComponent();
    auto* Anchor=Component<USceneComponent>(BP,TEXT("LookPivot"));
    auto* Lens=Component<UCameraComponent>(BP,TEXT("GameCamera"));
    Anchor->SetParent(Capsule);
    Lens->SetParent(Capsule);
    CastChecked<USceneComponent>(Anchor->ComponentTemplate)->SetRelativeLocation(FVector(0,0,27));
    auto* Cam=CastChecked<UCameraComponent>(Lens->ComponentTemplate);
    Cam->SetRelativeLocation(FVector(-430,0,27));
    Cam->bUsePawnControlRotation=false;
    Component<UArcSightComponent>(BP,TEXT("Sight"));
    BP->BlueprintDescription=TEXT("从 Connect View 复制接线。输入仍由角色或控制器提供，获得本地控制后启动。");
    Compile(BP);
    FGraph Bind(BP,TEXT("ConnectView"),UArcSightComponent::StaticClass(),TEXT("FollowCamera"),TEXT("Sight"));
    Read(Bind.Node,TEXT("GameCamera"),TEXT("Camera"),256,180);
    Read(Bind.Node,TEXT("LookPivot"),TEXT("PivotComponent"),256,248);
    Bind.Output(TEXT("Connected"));
    Note(Bind.G,TEXT("接入镜头   /   Camera 关闭 Use Pawn Control Rotation。观察点独立附着到角色。"));
    FGraph Release(BP,TEXT("DisconnectView"),UArcSightComponent::StaticClass(),TEXT("StopFollowing"),TEXT("Sight"));
    Note(Release.G,TEXT("交还镜头   /   本地玩家失去控制、切到演出镜头时调用。"),1360,376);
    Compile(BP);

    UEdGraph* G=FBlueprintEditorUtils::FindEventGraph(BP);
    if(!G){Verify(false,TEXT("No event graph"));return;}
    int32 Y=0;
    UK2Node_Event* Begin=FBlueprintEditorUtils::FindOverrideForFunction(BP,AActor::StaticClass(),TEXT("ReceiveBeginPlay"));
    if(!Begin) Begin=FKismetEditorUtilities::AddDefaultEventNode(BP,G,TEXT("ReceiveBeginPlay"),AActor::StaticClass(),Y);
    if(!Begin){Verify(false,TEXT("Missing BeginPlay"));return;}
    Begin->NodePosX=0;Begin->NodePosY=0;
    Begin->SetEnabledState(ENodeEnabledState::Enabled);
    auto* Local=Call(G,APawn::StaticClass(),TEXT("IsLocallyControlled"),0,140);
    auto* Branch=Make<UK2Node_IfThenElse>(G,400,0,[](auto*){});
    auto* BindNow=Call(G,nullptr,TEXT("ConnectView"),780,0,true);
    Then(Begin,Branch);
    Wire(Local,K::PN_ReturnValue,Branch,K::PN_Condition);
    Then(Branch,BindNow);
    Note(G,TEXT("本地玩家   /   若在 BeginPlay 之后才获得控制，请在获得控制时再调 Connect View。"),1280,420);
    int32 ExtraY=580;
    for (UEdGraphNode* N : G->Nodes)
    {
        if(auto* Event=Cast<UK2Node_Event>(N);Event && Event!=Begin)
        {
            Event->NodePosX=0; Event->NodePosY=ExtraY;ExtraY+=280;
        }
    }
    Save(BP);
}

static void Blade()
{
    UBlueprint* BP=Create(TEXT("BP_ArcBlade"),AActor::StaticClass());
    auto* Base=Component<USceneComponent>(BP,TEXT("BladeRoot"));
    auto* Tip=Component<USceneComponent>(BP,TEXT("BladeTip"),Base);
    CastChecked<USceneComponent>(Tip->ComponentTemplate)->SetRelativeLocation(FVector(120,0,0));
    Component<UArcEdgeComponent>(BP,TEXT("Edge"));
    BP->SimpleConstructionScript->ValidateSceneRootNodes();
    BP->BlueprintDescription=TEXT("附着于武器 Socket 的判定 Actor。刀根为原点，刀尖向前 120 cm。没有模型、自动伤害或 Tick。");
    Compile(BP);
    auto* C=UArcEdgeComponent::StaticClass();
    FGraph Begin(BP,TEXT("OpenWindow"),C,TEXT("BeginMarkerSwing"),TEXT("Edge"));
    Read(Begin.Node,TEXT("BladeRoot"),TEXT("BaseMarker"),256,184);
    Read(Begin.Node,TEXT("BladeTip"),TEXT("TipMarker"),256,252);
    Begin.Input(TEXT("Targets"),TEXT("Candidates"));
    Begin.Output(TEXT("Started"));
    Note(Begin.G,TEXT("01   开始攻击   /   传入邻域内候选胶囊。默认沿短弧转动，刀根做直线插值。"));
    FGraph Move(BP,TEXT("SampleWindow"),C,TEXT("AdvanceMarkerSwing"),TEXT("Edge"));
    Move.Input(TEXT("Targets"),TEXT("Candidates"));
    Move.Input(TEXT("DeltaSeconds"),TEXT("StepSeconds"));
    Move.Output(TEXT("Contacts"));
    Note(Move.G,TEXT("02   采样   /   动画更新后调用，时间单位为秒。遍历 Contacts，在角色或技能中处理命中。"));
    FGraph End(BP,TEXT("CloseWindow"),C,TEXT("EndSwing"),TEXT("Edge"));
    Note(End.G,TEXT("03   结束攻击   /   采样最后一次姿态后关闭窗口。受击中断、传送或换武器时也要调用。"),1360,380);
    Save(BP);
}


static void TestCamera(UWorld* World,UClass* C)
{
    ACharacter* P=World->SpawnActor<ACharacter>(C,FVector(0,0,88),FRotator::ZeroRotator);
    if(!P){Verify(false,TEXT("Spawn camera example"));return;}
    auto* Cam=P->FindComponentByClass<UCameraComponent>();
    auto* Sight=P->FindComponentByClass<UArcSightComponent>();
    UFunction* Bind=P->FindFunction(TEXT("ConnectView"));
    UFunction* Unbind=P->FindFunction(TEXT("DisconnectView"));
    if(!Cam || !Sight || !Bind || !Unbind){Verify(false,TEXT("Missing camera member"));return;}
    FStructOnScope Args(Bind);
    P->ProcessEvent(Bind,Args.GetStructMemory());
    auto* Flag=FindFProperty<FBoolProperty>(Bind,TEXT("Connected"));
    Verify(Flag && Flag->GetPropertyValue_InContainer(Args.GetStructMemory()),TEXT("Connected output"));
    Verify(Sight->IsComponentTickEnabled(),TEXT("Sight enabled"));
    Cam->SetWorldLocation(FVector(0,0,0));
    Sight->TickComponent(1.f/60.f,LEVELTICK_All,&Sight->PrimaryComponentTick);
    const FVector Want=P->GetActorLocation()+FVector(-430,0,27);
    Verify(!Sight->FollowView.bUnsafe && Cam->GetComponentLocation().Equals(Want,.05),TEXT("Camera pose"));
    P->ProcessEvent(Unbind,nullptr);
    Verify(!Sight->IsComponentTickEnabled(),TEXT("Sight disconnected"));
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_CAMERA location=%s disconnected=%d"),
        *Cam->GetComponentLocation().ToString(),!Sight->IsComponentTickEnabled());
}

static void TestBlade(UWorld* World,UClass* C)
{
    const FVector Center(1000,0,100);
    AActor* Weapon=World->SpawnActor<AActor>(C,Center,FRotator(0,-55,0));
    if(!Weapon){Verify(false,TEXT("Spawn weapon example"));return;}
    auto* Edge=Weapon->FindComponentByClass<UArcEdgeComponent>();
    UFunction* Begin=Weapon->FindFunction(TEXT("OpenWindow"));
    UFunction* Step=Weapon->FindFunction(TEXT("SampleWindow"));
    UFunction* End=Weapon->FindFunction(TEXT("CloseWindow"));
    if(!Edge || !Begin || !Step || !End){Verify(false,TEXT("Missing blade member"));return;}
    AActor* Enemy=World->SpawnActor<AActor>();
    auto* Shape=NewObject<UCapsuleComponent>(Enemy,TEXT("Torso"));
    Enemy->SetRootComponent(Shape);
    Shape->InitCapsuleSize(9,42);
    Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shape->RegisterComponent();
    Shape->SetWorldLocation(Center+FVector(80,0,0));
    auto SetCandidates=[&](UFunction* Function,FStructOnScope& Args)
    {
        auto* Array=FindFProperty<FArrayProperty>(Function,TEXT("Candidates"));
        if(!Array){Verify(false,TEXT("No candidate pin"));return;}
        FScriptArrayHelper Helper(Array,Array->ContainerPtrToValuePtr<void>(Args.GetStructMemory()));
        const int32 Id=Helper.AddValue();
        CastFieldChecked<FObjectPropertyBase>(Array->Inner)->SetObjectPropertyValue(Helper.GetRawPtr(Id),Shape);
    };
    FStructOnScope OpenArgs(Begin);
    SetCandidates(Begin,OpenArgs);
    Weapon->ProcessEvent(Begin,OpenArgs.GetStructMemory());
    auto* Started=FindFProperty<FBoolProperty>(Begin,TEXT("Started"));
    Verify(Edge->bActive && Started && Started->GetPropertyValue_InContainer(OpenArgs.GetStructMemory()),TEXT("Open output"));
    auto Sample=[&](float Yaw)
    {
        Weapon->SetActorRotation(FRotator(0,Yaw,0));
        FStructOnScope StepArgs(Step);
        SetCandidates(Step,StepArgs);
        auto* Number=FindFProperty<FNumericProperty>(Step,TEXT("StepSeconds"));
        if(!Number){Verify(false,TEXT("No seconds input"));return -1;}
        Number->SetFloatingPointPropertyValue(Number->ContainerPtrToValuePtr<void>(StepArgs.GetStructMemory()),.08);
        Weapon->ProcessEvent(Step,StepArgs.GetStructMemory());
        auto* Output=FindFProperty<FArrayProperty>(Step,TEXT("Contacts"));
        if(!Output){Verify(false,TEXT("No contacts output"));return -1;}
        FScriptArrayHelper Results(Output,Output->ContainerPtrToValuePtr<void>(StepArgs.GetStructMemory()));
        if(Results.Num())
        {
            const auto* Hit=reinterpret_cast<const FArcContact*>(Results.GetRawPtr(0));
            Verify(Hit->Target==Enemy && Hit->Fraction>0 && Hit->Fraction<1 && Hit->SecondsInSwing>0 && !Hit->bBlocked,
                TEXT("Incorrect contact data"));
        }
        return Results.Num();
    };
    const int32 Hits=Sample(55);
    const int32 Duplicates=Sample(-55);
    Verify(Hits==1 && Duplicates==0,TEXT("Short arc and deduplication"));
    Weapon->ProcessEvent(End,nullptr);
    Verify(!Edge->bActive,TEXT("Close output"));
    UE_LOG(LogTemp,Display,TEXT("ARCKIT_BLADE hits=%d repeat=%d closed=%d"),Hits,Duplicates,!Edge->bActive);
}

static void CheckAssets()
{
    UClass* Cam=LoadClass<ACharacter>(nullptr,TEXT("/Game/ArcLaneExamples/BP_ArcSightCharacter.BP_ArcSightCharacter_C"));
    UClass* Sword=LoadClass<AActor>(nullptr,TEXT("/Game/ArcLaneExamples/BP_ArcBlade.BP_ArcBlade_C"));
    if(!Cam || !Sword){Verify(false,TEXT("Cannot load generated classes"));return;}
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World){Verify(false,TEXT("Cannot create test world"));return;}
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    TestCamera(World,Cam);
    TestBlade(World,Sword);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
}


} // namespace Kit

int32 UArcExamplesCommandlet::Main(const FString& Params)
{
    if(FParse::Param(*Params,TEXT("LaneGenerate")))
    {
        Kit::Camera();
        Kit::Blade();
        if(Kit::Good)UE_LOG(LogTemp,Display,TEXT("ARCKIT_OK Generate"));
        return Kit::Good?0:1;
    }
    if(FParse::Param(*Params,TEXT("LaneCheck")))
    {
        Kit::CheckAssets();
        if(Kit::Good)UE_LOG(LogTemp,Display,TEXT("ARCKIT_OK Check"));
        return Kit::Good?0:1;
    }
    if(FParse::Param(*Params,TEXT("LaneStress")))
    {
        if(!RunArcStress())return 1;
        UE_LOG(LogTemp,Display,TEXT("ARCKIT_OK Stress"));
        return 0;
    }
    return 1;
}
