#include "MocapLiveLinkSource.h"

#include "ILiveLinkClient.h"
#include "LiveLinkTypes.h"
#include "Roles/LiveLinkAnimationRole.h"
#include "Roles/LiveLinkAnimationTypes.h"

FMocapLiveLinkSource::FMocapLiveLinkSource()
{
}

FMocapLiveLinkSource::~FMocapLiveLinkSource()
{
    // Ensure shutdown was called before destruction
    ensure(bIsShuttingDown.load());
}

// Called by the Live Link client immediately after registering source
void FMocapLiveLinkSource::ReceiveClient(ILiveLinkClient* InClient, FGuid InSourceGuid)
{
    Client = InClient;
    SourceGuid = InSourceGuid;
}

bool FMocapLiveLinkSource::IsSourceStillValid() const
{
    return !bIsShuttingDown.load() && Client != nullptr;
}

bool FMocapLiveLinkSource::RequestSourceShutdown()
{
    bIsShuttingDown.store(true);

    //LiveLink Bus should be forgotten after this has been called.
    if (Client != nullptr && bSubjectInitialized)
    {
        Client->RemoveSubject_AnyThread(SubjectKey);
    }

    return true;
}

FText FMocapLiveLinkSource::GetSourceType() const
{
    return FText::FromString(TEXT("Mocap Network Source"));
}

FText FMocapLiveLinkSource::GetSourceMachineName() const
{
    return FText::FromString(FPlatformProcess::ComputerName());
}

FText FMocapLiveLinkSource::GetSourceStatus() const
{
    return bIsShuttingDown.load()
        ? FText::FromString(TEXT("Offline"))
        : FText::FromString(TEXT("Streaming"));
}

void FMocapLiveLinkSource::InitializeSubject(
    FName SubjectName,
    const TArray<FName>& BoneNames,
    const TArray<int32>& BoneParents)
{
    // Must be called on the Game Thread
    check(IsInGameThread());
    check(Client != nullptr);
    check(BoneNames.Num() == BoneParents.Num());

    CachedSubjectName = SubjectName;

    // push the static skeleton data to the livelink service
    FLiveLinkStaticDataStruct StaticDataStruct(FLiveLinkSkeletonStaticData::StaticStruct());
    FLiveLinkSkeletonStaticData& SkeletonData =
        *StaticDataStruct.Cast<FLiveLinkSkeletonStaticData>();

    SkeletonData.BoneNames = BoneNames;
    SkeletonData.BoneParents = BoneParents;

    // Build the subject key from our registered source GUID
    SubjectKey = FLiveLinkSubjectKey(SourceGuid, SubjectName);

    this->BNames = BoneNames;
    this->BParents = BoneParents;

    Client->PushSubjectStaticData_AnyThread(
        SubjectKey,
        ULiveLinkAnimationRole::StaticClass(),
        MoveTemp(StaticDataStruct)
    );

    bSubjectInitialized = true;

    UE_LOG(LogTemp, Log,
        TEXT("FMocapLiveLinkSource: Initialized subject '%s' with %d bones"),
        *SubjectName.ToString(), BoneNames.Num());
}

/// <summary>
/// This is called inside the Beginplay or initiasation of a Source or TargetAvatar to construct the bonehierarchy and login the LiveLink connection to the client.
/// </summary>
/// <param name="SourceName"></param>
/// <param name="anim"></param>
/// <param name="jointinfo"></param>
/// <returns></returns>
TSharedPtr<FMocapLiveLinkSource> FMocapLiveLinkSource::InitializeLiveLinkSource(FName SourceName,
    UBVHAnimation* anim, 
    TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName)
{
    check(IsInGameThread());

    if (!IModularFeatures::Get().IsModularFeatureAvailable(ILiveLinkClient::ModularFeatureName))
    {
        UE_LOG(LogTemp, Error, TEXT("FMocapLiveLinkSource: LiveLink client unavailable"));
        return nullptr;
    }

    ILiveLinkClient& Client = IModularFeatures::Get()
        .GetModularFeature<ILiveLinkClient>(ILiveLinkClient::ModularFeatureName);

    TSharedPtr<FMocapLiveLinkSource> Source = MakeShared<FMocapLiveLinkSource>();
    Client.AddSource(Source);

    TArray<FName>  BoneNames;
    TArray<int32>  BoneParents;

    Source->BuildSkeleton(BoneNames, BoneParents, anim, MeshAndName);

    Source->InitializeSubject(SourceName, BoneNames, BoneParents);

    return Source;
}

void FMocapLiveLinkSource::PushFrame(const TArray<FTransform>& LocalSpaceTransforms)
{
    // Early-out guards — these are cheap and prevent crashes during shutdown
    if (bIsShuttingDown.load() || !bSubjectInitialized || Client == nullptr)
    {
        return;
    }

    FLiveLinkFrameDataStruct FrameDataStruct(FLiveLinkAnimationFrameData::StaticStruct());
    FLiveLinkAnimationFrameData& AnimFrame =
        *FrameDataStruct.Cast<FLiveLinkAnimationFrameData>();

    // Copy local-space transforms directly into the frame data struct for live link service
    AnimFrame.Transforms = LocalSpaceTransforms;

    // Tag with current world time for the Live Link Buffer
    AnimFrame.WorldTime = FLiveLinkWorldTime(FPlatformTime::Seconds());

    Client->PushSubjectFrameData_AnyThread(SubjectKey, MoveTemp(FrameDataStruct));
}

void FMocapLiveLinkSource::BuildSkeleton(TArray<FName>& BoneNames, TArray<int32>& BoneParents, UBVHAnimation* ubvhanim, TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName)
{
    if (ubvhanim != nullptr) {
        UE_LOG(LogTemp, Log, TEXT("BVHAnimation found, proceed with building skeleton from BVH."));
		BuildSkeletonFromAnim(ubvhanim, BoneNames, BoneParents);
    }
    else {
        if (MeshAndName != nullptr) {
            UE_LOG(LogTemp, Log, TEXT("JointInfo found, proceed with building skeleton from JointInfo."));
			BuildSkeletonFromJointInfo(MeshAndName, BoneNames, BoneParents);
        }
    }
}

/// <summary>
/// Gets the relevant joints from the BVHanimation and fills Bonenames and their Parents accordingly.
/// </summary>
/// <param name="anim"></param>
/// <param name="BoneNames"></param>
/// <param name="BoneParents"></param>
void FMocapLiveLinkSource::BuildSkeletonFromAnim(UBVHAnimation* anim, TArray<FName>& BoneNames, TArray<int32>& BoneParents)
{
        TArray<TTuple<FString, int32>> hierarchy = anim->GetJointHierarchy();

        BoneNames.Reserve(hierarchy.Num());
        BoneParents.Reserve(hierarchy.Num());

        for (TTuple<FString, int32> tuple : hierarchy) {
            BoneNames.Add(FName(*tuple.Key));
			BoneParents.Add(tuple.Value);
        }
}

void FMocapLiveLinkSource::BuildSkeletonFromJointInfo(TTuple<UPoseableMeshComponent*, TArray<FName>>* MeshAndName, TArray<FName>& BoneNames, TArray<int32>& BoneParents)
{
    UPoseableMeshComponent* mesh = MeshAndName->Key;
    TArray<FName> bnames = MeshAndName->Value;

    BoneNames.Reserve(bnames.Num());
    BoneParents.Reserve(bnames.Num());

    for (int i = 0; i < bnames.Num(); i++) {
        BoneNames.Add(bnames[i]);
		FName ParentName = mesh->GetParentBone(bnames[i]);
        if (ParentName != NAME_None) {
            int32 ParentIndex = bnames.IndexOfByKey(ParentName);
            BoneParents.Add(ParentIndex);
        }
        else {
            BoneParents.Add(-1); // Root bone has no parent, so we add -1 to the BoneParents array.
		}
		//BoneParents.Add(mesh->GetBoneIndex(mesh->GetParentBone(bnames[i]))); //We need the index of Bonenames for the matrix calculations later, so we need to add the parent index of the current bone to the BoneParents array.

    }
}

void FMocapLiveLinkSource::BuildSkeletonFromPoseableMesh(UPoseableMeshComponent* PoseableMesh, TArray<FName>& BoneNames, TArray<int32>& BoneParents)
{
	if (PoseableMesh == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("PoseableMesh is null. Cannot build skeleton."));
        return;
    }

	USkeletalMesh* SkeletalMesh = PoseableMesh->SkeletalMesh;
	if (SkeletalMesh == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("PoseableMesh does not have a SkeletalMesh. Cannot build skeleton."));
        return;
    }

	const FReferenceSkeleton& RefSkeleton = SkeletalMesh->GetRefSkeleton();
	const int32 BoneCount = RefSkeleton.GetNum();

	BoneNames.Reserve(BoneCount);
	BoneParents.Reserve(BoneCount);

	for (int i = 0; i < BoneCount; ++i)
    {
        BoneNames.Add(RefSkeleton.GetBoneName(i));
        BoneParents.Add(RefSkeleton.GetParentIndex(i));
    }

    UE_LOG(LogTemp, Log,
        TEXT("BuildSkeletonFromPoseableMesh: Extracted %d bones from '%s'"),
        BoneCount, *SkeletalMesh->GetName());
}

/// <summary>
/// Using this method all Joints explode into Oblivion
/// </summary>
/// <param name="PoseableMesh"></param>
/// <param name="LocalSpaceTransforms"></param>
void FMocapLiveLinkSource::GetRelativeLocalTransformForCurrentPoseableMesh(UPoseableMeshComponent* PoseableMesh, TArray<FTransform>& LocalSpaceTransforms)
{
    if (PoseableMesh == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("PoseableMesh is null. Cannot get local transforms."));
        return;
    }
    USkeletalMesh* SkeletalMesh = PoseableMesh->SkeletalMesh;
    if (SkeletalMesh == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("PoseableMesh does not have a SkeletalMesh. Cannot get local transforms."));
        return;
    }
    
    TArray<TTuple<FTransform, int32>> globalTransformsToParent;

    for (int i = 0; i< this->BNames.Num(); ++i)
    {
        globalTransformsToParent.Add(MakeTuple(PoseableMesh->GetBoneTransformByName(this->BNames[i], EBoneSpaces::WorldSpace), this->BParents[i]));
        //LocalSpaceTransforms[i].SetLocation(LocalSpaceTransforms[i].GetLocation()/100);
	}

    for (int i = 0; i < this->BNames.Num(); ++i)
    {
        FTransform globalToParent = globalTransformsToParent[i].Key;
        int32 parentIndex = globalTransformsToParent[i].Value;
        if (parentIndex >= 0)
        {
            FTransform parentGlobalToParent = globalTransformsToParent[parentIndex].Key;
            FMatrix parentGlobalToParentMatrix = parentGlobalToParent.ToMatrixNoScale();
            //FTransform localTrans = globalToParent.GetRelativeTransform(parentGlobalToParent);
			FMatrix localtransMatrix = globalToParent.ToMatrixNoScale() * parentGlobalToParentMatrix.Inverse();
			localtransMatrix.SetOrigin(localtransMatrix.GetOrigin() / 100);
			FTransform localTrans = FTransform(localtransMatrix);
            //localtrans.SetLocation(localtrans.GetLocation() / 100);
			//localtrans.SetScale3D(FVector(1, 1, 1));
            LocalSpaceTransforms.Add(localTrans);
        }
        else
        {
            // Root bone, local transform is the same as global transform
			FMatrix globalToParentMatrix = globalToParent.ToMatrixNoScale();
			globalToParentMatrix.SetOrigin(globalToParentMatrix.GetOrigin() / 100);
			//globalToParent.SetLocation(globalToParent.GetLocation() / 100);
			//globalToParent.SetScale3D(FVector(1, 1, 1));
            LocalSpaceTransforms.Add(FTransform(globalToParentMatrix));
        }
	}
}

/// <summary>
/// Applies same logic as GetRelativeLocalTransformForCurrentPoseableMesh but for an array of FMatrix instead of a PoseableMesh. 
/// Needs to be tested for DirectTargetAvatar.
/// </summary>
/// <param name="TransformMatrices"></param>
/// <param name="LocalSpaceTransforms"></param>
void FMocapLiveLinkSource::GetRelativeLocalTransformForMatrices(const TArray<FMatrix>& TransformMatrices, TArray<FTransform>& LocalSpaceTransforms)
{
    if (TransformMatrices.Num() <= 0) {
        UE_LOG(LogTemp, Error, TEXT("TransformMatrices array is empty. Cannot get local transforms."));
        return;
    }

    check(TransformMatrices.Num() == this->BNames.Num());

    LocalSpaceTransforms.Reserve(BNames.Num());

	for (int i = 0; i < TransformMatrices.Num(); ++i)
    {
        FMatrix globalMatrice = TransformMatrices[i];
        int32 parentIndex = this->BParents[i];
        if (parentIndex >= 0)
        {
            FMatrix parentmatrix = TransformMatrices[parentIndex];
            FMatrix localTransMatrix = globalMatrice * parentmatrix.Inverse(); 
            localTransMatrix.SetOrigin(localTransMatrix.GetOrigin() / 100);
			FTransform localTrans = FTransform(localTransMatrix);
			localTrans.SetScale3D(FVector(1, 1, 1));
            LocalSpaceTransforms.Add(localTrans);
        }
        else
        {
            // Root bone, local transform is the same as global transform
            globalMatrice.SetOrigin(globalMatrice.GetOrigin() / 100);
            FTransform globalTrans = FTransform(globalMatrice);
            globalTrans.SetScale3D(FVector(1, 1, 1));
            LocalSpaceTransforms.Add(globalTrans);
        }
    }
	
}

TArray<FTransform> FMocapLiveLinkSource::GetCurrentSkeletalMeshGlobalPose(USkeletalMeshComponent* SkeletalMesh)
{
	TArray<FTransform> GlobalPose;

    for(FName bone : BNames)
    {
        GlobalPose.Add(SkeletalMesh->GetBoneTransform(SkeletalMesh->GetBoneIndex(bone)));
    }
    return GlobalPose;
}
