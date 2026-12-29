#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArcEdgeComponent.generated.h"

class UCapsuleComponent;
class USceneComponent;

USTRUCT(BlueprintType)
struct ARCEDGE_API FArcBladePose
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FVector Base = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FVector Tip = FVector::ZeroVector;
    /** Enable when the blade and grip rotate together around a known world-space point. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") bool bOrbit = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FVector Anchor = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct ARCEDGE_API FArcHurtBody
{
    GENERATED_BODY()

    /** Stable identity for one part of a target. Use different slots for head, body and shield. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") TObjectPtr<AActor> Target = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FName Slot;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FVector A = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") FVector B = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="0")) float Radius = 25;
    /** A shield / parry. First contact closes the swing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") bool bStopsBlade = false;
};

USTRUCT(BlueprintType)
struct ARCEDGE_API FArcContact
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") TObjectPtr<AActor> Target = nullptr;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") FName Slot;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") FVector Point = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") FVector Normal = FVector::UpVector;
    /** Fraction in this pair of samples, not a position in a montage. */
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") float Fraction = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") float SecondsInSwing = 0;
    /** Positive values are near contacts inside the configured spatial tolerance. */
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") float SeparationCm = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") bool bBlocked = false;
};

UENUM(BlueprintType)
enum class EArcTestResult : uint8
{
    Miss, Contact, BudgetExceeded, InvalidPose
};

USTRUCT(BlueprintType)
struct ARCEDGE_API FArcEdgeStats
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") int32 Tested = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") int32 DistanceChecks = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") int32 Occluded = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") int32 Unresolved = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") int32 Reseeded = 0;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") bool bDiscontinuity = false;
};

/** Explicit time samples. No implicit tick, global actor lookup, damage, replication or animation dependency. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class ARCEDGE_API UArcEdgeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UArcEdgeComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="0")) float BladeRadius = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="0.001",ClampMax="1")) float ToleranceCm = .05f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="8",ClampMax="4096")) int32 MaxChecksPerBody = 256;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="1")) float TeleportCm = 350;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge", meta=(ClampMin="0.01")) float MaxGapSeconds = .25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") bool bTestCover = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") TEnumAsByte<ECollisionChannel> CoverChannel = ECC_Visibility;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="ArcEdge") TArray<TObjectPtr<AActor>> IgnoreCover;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") FArcEdgeStats LastStep;
    UPROPERTY(BlueprintReadOnly, Category="ArcEdge") bool bActive = false;

    /** Cache a snapshot at the start of a damage window. */
    UFUNCTION(BlueprintCallable, Category="ArcEdge")
    void BeginSwing(const FArcBladePose& Pose, const TArray<FArcHurtBody>& Bodies);

    /** Query all supplied targets. Results are ordered by first contact, once per target per swing. */
    UFUNCTION(BlueprintCallable, Category="ArcEdge")
    TArray<FArcContact> AdvanceSwing(const FArcBladePose& Pose, const TArray<FArcHurtBody>& Bodies, float DeltaSeconds);

    UFUNCTION(BlueprintCallable, Category="ArcEdge")
    void EndSwing();

    /** Stateless query. The body may be a plain geometry sample without a Target. No cover test or deduplication. */
    UFUNCTION(BlueprintCallable, Category="ArcEdge")
    EArcTestResult TestInterval(const FArcBladePose& From, const FArcBladePose& To, const FArcHurtBody& PreviousBody,
        const FArcHurtBody& CurrentBody, FArcContact& Contact, int32& Checks) const;

    UFUNCTION(BlueprintPure, Category="ArcEdge")
    static FArcHurtBody ReadCapsule(UCapsuleComponent* Capsule, FName Slot, bool bStopsBlade = false);

    UFUNCTION(BlueprintCallable, Category="ArcEdge")
    static bool ReadBlade(USceneComponent* Weapon, FName BaseSocket, FName TipSocket, FArcBladePose& Pose);

    /** Optional workflow for two SceneComponents attached to the weapon. Supply a pivot only for a known orbit. */
    UFUNCTION(BlueprintCallable, Category="ArcEdge|Markers")
    bool BeginMarkerSwing(USceneComponent* BaseMarker, USceneComponent* TipMarker,
        const TArray<UCapsuleComponent*>& Targets, USceneComponent* OrbitPivot = nullptr);

    /** Call after movement and animation. Missing markers cancel the window. Rebuild the candidate list as needed. */
    UFUNCTION(BlueprintCallable, Category="ArcEdge|Markers")
    TArray<FArcContact> AdvanceMarkerSwing(const TArray<UCapsuleComponent*>& Targets, float DeltaSeconds);

private:
    FArcBladePose PreviousPose;
    UPROPERTY(Transient) TArray<FArcHurtBody> Previous;
    TSet<TWeakObjectPtr<AActor>> Consumed;
    double Clock = 0;
    TWeakObjectPtr<USceneComponent> Grip, PointMarker, CenterMarker;
    bool bHasCenter = false;
};
