#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ArcSightComponent.h"
#include "CourtMesh.h"
#include "ArcLaneMode.generated.h"

UCLASS()
class AArcLaneMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArcLaneMode();
    virtual void StartPlay() override;
    virtual void Tick(float Dt) override;
private:
    friend class ALaneHUD;
    UPROPERTY() TObjectPtr<UArcSightComponent> Sight;
    UPROPERTY() TObjectPtr<UArcEdgeComponent> Edge;
    UPROPERTY() TObjectPtr<class USpringArmComponent> Native;
    UPROPERTY() TObjectPtr<class ACameraActor> Camera;
    UPROPERTY() TObjectPtr<class UBoxComponent> Door;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LiveMesh;
    UPROPERTY() TArray<TObjectPtr<AActor>> Targets;
    Court::FFigure Hero;
    TArray<Court::FFigure> Guards;
    TArray<Court::FBurst> Sparks;
    TArray<Court::FPiece> Walls;
    TArray<FArcHurtBody> Bodies;
    FArcSightView View;
    FVector Velocity = FVector::ZeroVector;
    FVector DashDir = FVector::ZeroVector;
    FRotator Desired = FRotator(-13,0,0);
    double Time = 0, Dash = 0, Attack = -1, NextSwing = 0, HalfLife = 0;
    int32 Lock = -1, Mode = 1, Count = 0, Frame = 0, Total = 0, Samples = 0;
    int32 Marked = 0, Sampled = 0;
    bool bNative = false, bDiscrete = false, bHud = true, bTest = false, bShots = false, bRecord = false;
    bool bInitialNative = false, bReady = false;
    FString CaptureDir;

    void SwitchTo(int32 NewMode);
    void Input(float Dt);
    void Animate(float Dt);
    void Combat(float Dt);
    void UpdateCamera(float Dt);
    void BuildWorld();
    void DrawWorld();
    void Capture();
    void Finish(bool Ok);
    bool RunChecks();
    int32 InputFailures=0;
    void TestPlayerInput();
    FVector NativeEye(FVector Pivot,FRotator Direction,float Dt);
    static FVector Path(int32 Trial,double T,FRotator& Rot,FVector& Gate);
};

UCLASS()
class ALaneHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
