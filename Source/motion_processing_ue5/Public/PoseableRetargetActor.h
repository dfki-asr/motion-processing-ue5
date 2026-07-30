#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/PoseSnapshot.h"
#include "ProxyAnimInstance.h"
#include "PoseableRetargetActor.generated.h"

UCLASS()
class MOTION_PROCESSING_UE5_API APoseableRetargetActor : public AActor
{
    GENERATED_BODY()

public:
    APoseableRetargetActor();

    // ── Components ─────────────────────────────────────────────────────────────
    // The source: receives animation data in world/global coordinates
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retarget")
    UPoseableMeshComponent* PoseableMesh;

    // Hidden proxy: bridges PoseableMesh → IK Retargeter
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retarget")
    USkeletalMeshComponent* RetargetProxyMesh;

    // Final output: driven by the IK Retargeter
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retarget")
    USkeletalMeshComponent* TargetMesh;

    // ── Config ─────────────────────────────────────────────────────────────────
    // Set these in the Blueprint child class defaults
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Retarget|Setup")
    USkeletalMesh* SourceSkeletalMesh;   // Same skeleton as PoseableMesh

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Retarget|Setup")
    USkeletalMesh* TargetSkeletalMesh;   // The skeleton you want to drive

    // ── Debug ──────────────────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Retarget|Debug")
    bool bShowProxyMesh = false;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    void InitializeProxy();
    void FeedPoseToProxy();

    TArray<FTransform> CachedWorldTransforms;
    bool bProxyInitialized = false;
};