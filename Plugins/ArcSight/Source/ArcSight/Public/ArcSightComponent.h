#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArcSightComponent.generated.h"

/** World-space output. A cut indicates a discontinuity, including a deliberate reset. */
USTRUCT(BlueprintType)
struct ARCSIGHT_API FArcSightView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="ArcSight") FVector Location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") float Distance = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") float YawOffset = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") float PitchOffset = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") int32 Candidate = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") int32 Queries = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") bool bCut = true;
    /** No safe camera sphere could be verified. Switch to your close-up fallback. */
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") bool bUnsafe = true;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight") bool bFocusBlocked = false;
};

/** Call once per local view after movement. Does not take over input, FOV, or the PlayerCameraManager. */
UCLASS(ClassGroup=(Camera), meta=(BlueprintSpawnableComponent))
class ARCSIGHT_API UArcSightComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UArcSightComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="1", Units="cm"))
    float ArmLength = 430;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="1", Units="cm"))
    float Radius = 16;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight")
    TEnumAsByte<ECollisionChannel> Channel = ECC_Camera;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="0", ClampMax="55"))
    float MaxYaw = 28;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="0", ClampMax="50"))
    float MaxLift = 22;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="0", ClampMax="0.5", Units="s"))
    float Anticipation = .30f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="1"))
    float SteerDegreesPerSecond = 140;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="1"))
    float ReturnCmPerSecond = 430;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight", meta=(ClampMin="1"))
    float TeleportCm = 500;
    /** Recenter on the pivot. Disable when the game needs a fixed aiming direction. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight") bool bReframe = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight") TArray<TObjectPtr<AActor>> IgnoreActors;

    /** DesiredRotation points forward from the unimpeded camera. FocusActor is optional and ignored by the probes. */
    UFUNCTION(BlueprintCallable, Category="ArcSight")
    FArcSightView SolveView(FVector Pivot, FRotator DesiredRotation, FVector VelocityCmPerSec, float DeltaSeconds,
        AActor* FocusActor = nullptr, FVector FocusOffset = FVector(0,0,0));

    UFUNCTION(BlueprintCallable, Category="ArcSight")
    void ResetView();

    /** Optional local setup. Pivot and Camera should be separate components. Camera must not use control rotation itself. */
    UFUNCTION(BlueprintCallable, Category="ArcSight")
    bool FollowCamera(class UCameraComponent* Camera, class USceneComponent* PivotComponent, bool bUseViewRotation = true);

    /** Stop writing to the camera, leaving its last transform in place. */
    UFUNCTION(BlueprintCallable, Category="ArcSight")
    void StopFollowing();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight|Follow") TObjectPtr<AActor> FocusTarget;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcSight|Follow") FVector TargetOffset = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="ArcSight|Follow") FArcSightView FollowView;

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    TWeakObjectPtr<UCameraComponent> Output;
    TWeakObjectPtr<USceneComponent> Anchor;
    bool bFromPawn = false;
    bool bLive = false;
    FArcSightView Last;
    FVector PrevPivot = FVector::ZeroVector;
    FRotator PrevControl = FRotator::ZeroRotator;
    TWeakObjectPtr<class UPrimitiveComponent> Watched;
    FTransform LastObstacle = FTransform::Identity;
    double MovingFor = 0;
    double Hold = 0;
};
