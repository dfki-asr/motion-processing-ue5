#pragma once

#include "CoreMinimal.h"
#include "ILiveLinkSource.h"
#include "LiveLinkTypes.h"
#include "BVHAnimation.h"
#include "Roles/LiveLinkAnimationTypes.h"
#include <Components/PoseableMeshComponent.h>
#include <Components/SkeletalMeshComponent.h>

// Forward declarations
class ILiveLinkClient;

/**
 * A programmatic Live Link source that receives local-space bone transforms
 * from your network receiver and pushes them into the Live Link pipeline.
 *
 * Lifetime: Create on Game Thread, push frames from any thread,
 *           destroy via RequestSourceShutdown on Game Thread.
 */
class MOTION_PROCESSING_UE5_API FMocapLiveLinkSource : public ILiveLinkSource
{
public:
    FMocapLiveLinkSource();
    virtual ~FMocapLiveLinkSource();

    //~ ILiveLinkSource interface
    virtual void ReceiveClient(ILiveLinkClient* InClient, FGuid InSourceGuid) override;
    virtual void InitializeSettings(ULiveLinkSourceSettings* Settings) override {}
    virtual bool IsSourceStillValid() const override;
    virtual bool RequestSourceShutdown() override;
    virtual FText GetSourceType() const override;
    virtual FText GetSourceMachineName() const override;
    virtual FText GetSourceStatus() const override;
    //~ End ILiveLinkSource interface

    /**
     * Call ONCE on the Game Thread after registration.
     * Defines the source skeleton — bone names and parent indices.
     *
     * @param SubjectName   Name that will appear in the Live Link panel
     * @param BoneNames     Ordered list matching your BVH hierarchy
     * @param BoneParents   Parent index per bone (-1 for root)
     */
    void InitializeSubject(
        FName SubjectName,
        const TArray<FName>& BoneNames,
        const TArray<int32>& BoneParents
    );

    static TSharedPtr<FMocapLiveLinkSource> InitializeLiveLinkSource(FName SourceName, UBVHAnimation* anim = nullptr, TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName = nullptr);


    /**
     * Call every network tick
     * LocalSpaceTransforms must be in the same order as BoneNames above.
     */
    void PushFrame(const TArray<FTransform>& LocalSpaceTransforms);

    /** The subject name, used externally to configure AnimBlueprints for LiveLink Pose node */
    FName GetSubjectName() const { return CachedSubjectName; }

    void BuildSkeleton(TArray<FName>& BoneNames, TArray<int32>& BoneParents, UBVHAnimation* ubvhanim = nullptr, TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName = nullptr);
	void BuildSkeletonFromAnim(UBVHAnimation* anim, TArray<FName>& BoneNames, TArray<int32>& BoneParents);
	void BuildSkeletonFromJointInfo(TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName, TArray<FName>& BoneNames, TArray<int32>& BoneParents);

    void BuildSkeletonFromPoseableMesh(UPoseableMeshComponent* PoseableMesh, TArray<FName>& BoneNames, TArray<int32>& BoneParents);

	void GetRelativeLocalTransformForCurrentPoseableMesh(UPoseableMeshComponent* PoseableMesh, TArray<FTransform>& LocalSpaceTransforms);

	void GetRelativeLocalTransformForMatrices(const TArray<FMatrix>& TransformMatrices, TArray<FTransform>& LocalSpaceTransforms);
 
    TArray<FTransform> GetCurrentSkeletalMeshGlobalPose(USkeletalMeshComponent* SkeletalMesh);


private:
 
    ILiveLinkClient* Client = nullptr;
    FGuid               SourceGuid;
    FLiveLinkSubjectKey SubjectKey;
    FName               CachedSubjectName;

    TArray<FName> BNames;
    TArray<int32> BParents;

    bool bSubjectInitialized = false;

    std::atomic<bool> bIsShuttingDown{ false };
};