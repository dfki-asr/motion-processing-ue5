#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/PoseSnapshot.h"
#include "ProxyAnimInstance.generated.h"

UCLASS()
class MOTION_PROCESSING_UE5_API UProxyAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    // The AnimBP reads from this every frame via a Pose Snapshot node
    UPROPERTY(BlueprintReadWrite, Category = "Retarget")
    FPoseSnapshot ProxyPoseSnapshot;
};