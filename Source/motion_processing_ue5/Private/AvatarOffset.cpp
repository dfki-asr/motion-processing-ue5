#include "AvatarOffset.h"

UAvatarOffset::UAvatarOffset()
{
	PrimaryComponentTick.bCanEverTick = false;
}

/// <summary>
/// This function repositions and rotates an avatar, however in the current architecture it introduces footsliding and sliding animations.
/// Its called after Visualizeframe to update the animation on a per frame basis.
/// </summary>
/// <param name="Avatar"></param>
void UAvatarOffset::SimpleReposition(AActor* Avatar)
{
        FVector actorLocation = this->GetOwner()->GetActorLocation();
        FVector newLocation = actorLocation + this->LocationOffset;
        this->GetOwner()->SetActorLocation(newLocation);


    if (!this->RotationOffset.IsNearlyZero())
    {
        FQuat rotationQuat = this->RotationOffset.Quaternion();
        FQuat actorquat = this->GetOwner()->GetActorRotation().Quaternion();
        this->GetOwner()->SetActorRotation((rotationQuat * actorquat).Rotator());
    }
}


void UAvatarOffset::RepositionAndRotationAroundOffset(FMatrix* RootLocalMat)
{
    // 1. Extract the original local translation
    FVector OriginalLocation = RootLocalMat->GetOrigin();
    

    // 2. Create the rotation matrix from your offset
    FMatrix RotMat = FRotationMatrix(this->RotationOffset);

    // 3. Rotate the Location
    FVector RotatedLocation = RotMat.TransformPosition(OriginalLocation);
	


    // 4. Rotate Orientation
    // Remove translation to rotate the basis vectors only
    RootLocalMat->SetOrigin(FVector::ZeroVector);
    *RootLocalMat = *RootLocalMat * RotMat; // Order depends on if offset is Global or Local

    // 5. RE-APPLY POSITION + YOUR CUSTOM OFFSET
    RootLocalMat->SetOrigin(RotatedLocation + this->LocationOffset);
    
}

void UAvatarOffset::CalculateOffetsFromAlignmentTarget()
{
    if (!AlignmentTarget) {
        UE_LOG(LogTemp, Warning, TEXT("AlignmentTarget is not set. Offsets will not be calculated."));
        return;
    }
    // Calculate location offset
    LocationOffset = AlignmentTarget->GetActorLocation() - this->GetOwner()->GetActorLocation();
	LocationOffset.Z = 0; // Ignore vertical offset 
    // Calculate rotation offset
    FRotator targetRotation = AlignmentTarget->GetActorRotation();
    FRotator currentRotation = this->GetOwner()->GetActorRotation();
	RotationOffset = targetRotation - currentRotation;
}

/// <summary>
/// Calculates the offsets for a specific frame of the animation, allowing for adjustments to get the animation at a certain position in the world. 
/// Called after global Position is calculated.
/// </summary>
/// <param name="Frame"></param>
/// <param name="anim"></param>
void UAvatarOffset::CalculateOffsetsFromAlignmentTargetForFrame(int32 f, UBVHAnimation* anim, const FString& FilePath)
{
    //Get Root global Position at Frame f. 

    TArray<FVector> globalPos = anim->GetGlobalJointPositions(f);
    TArray<FQuat> globalRot = anim->GetGlobalJointRotations(f);

    



	FRotator targetRotation = AlignmentTarget->GetActorRotation();
	FRotator currentRotation = (globalRot[0]).Rotator();
	RotationOffset = targetRotation - currentRotation;

    // Rotate the position of the root around the Offset so we anticipate where it will be after rotating.
    FMatrix RotMat = FRotationMatrix(this->RotationOffset);
    FVector rotatedPos = RotMat.TransformPosition(globalPos[0]);

    //Calculate the location and rotation offset
    LocationOffset = AlignmentTarget->GetActorLocation() - (rotatedPos + this->GetOwner()->GetActorLocation());
    //anim->SetHeightToBasePosition(AlignmentTarget->GetActorLocation().Z);
    LocationOffset.Z = 0; // Set Vertical Offset to Z of Spawn

    this->targetLocationSet = true; // Little hack so we reinit BVHAnimation and the offset is applied again.
	anim->LoadBVHFile(FilePath);

	//Transform into local space of the root bone (so that it can be applied in the same way as the static offset)


    //Transform into global space and apply Offset to avatar.
}



void UAvatarOffset::BeginPlay()
{
	Super::BeginPlay();
    if (TargetFrame == 0) {
        targetLocationSet = true;
    }
    if(AlignmentTarget) {
        CalculateOffetsFromAlignmentTarget();
	}
}