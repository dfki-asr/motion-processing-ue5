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

    // 3. ROTATE THE LOCATION
    // This ensures that if the character was 100 units "forward", 
    // and you rotate 90 degrees, they are now 100 units "left".
    FVector RotatedLocation = RotMat.TransformPosition(OriginalLocation);

    // 4. ROTATE THE ORIENTATION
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



void UAvatarOffset::BeginPlay()
{
	Super::BeginPlay();
    if(AlignmentTarget) {
        CalculateOffetsFromAlignmentTarget();
	}
}