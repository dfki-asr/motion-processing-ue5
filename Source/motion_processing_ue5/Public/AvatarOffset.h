#pragma once

#include "CoreMinimal.h"
#include "BVHAnimation.h"
#include "Components/ActorComponent.h"
#include "AvatarOffset.generated.h"


/**
 * AvatarOffset Component manages location and rotation offsets for avatars.
 * Applies offsets during animation initialization to preserve bone hierarchies and avoid sliding.
 */
UCLASS(ClassGroup = (Avatar), meta = (BlueprintSpawnableComponent))
class MOTION_PROCESSING_UE5_API UAvatarOffset : public UActorComponent
{
	GENERATED_BODY()

public:
	UAvatarOffset();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Alignment")
	AActor* AlignmentTarget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offsets")
	FVector LocationOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offsets")
	FRotator RotationOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offsets")
	int32 TargetFrame = 0;

	bool targetLocationSet = false;

	/**
	 * Simple reposition - applies offset every frame (causes foot sliding)
	 * @param Avatar - The actor to reposition
	 */
	void SimpleReposition(AActor* Avatar);

	/**
	 * Rotation around offset - applies rotation and translation (causes incorrect rotation)
	 * @param Avatar - The actor to rotate
	 */
	void RepositionAndRotationAroundOffset(FMatrix* RootLocalMat);

	void CalculateOffetsFromAlignmentTarget();

	void CalculateOffsetsFromAlignmentTargetForFrame(int32 Frame, UBVHAnimation* anim,const FString& FilePath);

protected:
	virtual void BeginPlay() override;
};