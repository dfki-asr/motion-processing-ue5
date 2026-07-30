#include "PoseableRetargetActor.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"

APoseableRetargetActor::APoseableRetargetActor()
{
    PrimaryActorTick.bCanEverTick = true;
    // Tick early so proxy is ready before target AnimBP evaluates
    PrimaryActorTick.TickGroup = TG_PrePhysics;

    // ── Create components ───────────────────────────────────────────────────
    PoseableMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("PoseableMesh"));
    SetRootComponent(PoseableMesh);

    RetargetProxyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RetargetProxyMesh"));
    RetargetProxyMesh->SetupAttachment(RootComponent);

    TargetMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("TargetMesh"));
    TargetMesh->SetupAttachment(RootComponent);
}

// ─────────────────────────────────────────────────────────────────────────────

void APoseableRetargetActor::BeginPlay()
{
    Super::BeginPlay();
    InitializeProxy();
}

// ─────────────────────────────────────────────────────────────────────────────

void APoseableRetargetActor::InitializeProxy()
{
    if (!SourceSkeletalMesh || !TargetSkeletalMesh)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("PoseableRetargetActor: Assign SourceSkeletalMesh and TargetSkeletalMesh in defaults!"));
        return;
    }

    // ── Proxy setup ────────────────────────────────────────────────────────
    RetargetProxyMesh->SetSkeletalMeshAsset(SourceSkeletalMesh);
    RetargetProxyMesh->SetVisibility(bShowProxyMesh);
    RetargetProxyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RetargetProxyMesh->SetAnimInstanceClass(UProxyAnimInstance::StaticClass());

    // Make sure proxy ticks before the target AnimBP
    RetargetProxyMesh->PrimaryComponentTick.TickGroup = TG_PrePhysics;

    // ── Target setup ───────────────────────────────────────────────────────
    TargetMesh->SetSkeletalMeshAsset(TargetSkeletalMesh);
    // AnimBP will be assigned from Blueprint (see Part 4)

    // ── Pre-allocate cache ─────────────────────────────────────────────────
    const int32 NumBones = SourceSkeletalMesh->GetRefSkeleton().GetNum();
    CachedWorldTransforms.SetNum(NumBones);

    bProxyInitialized = true;
    UE_LOG(LogTemp, Log,
        TEXT("PoseableRetargetActor: Proxy initialized with %d bones."), NumBones);
}

// ─────────────────────────────────────────────────────────────────────────────

void APoseableRetargetActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bProxyInitialized)
    {
        FeedPoseToProxy();
    }
}

// ─────────────────────────────────────────────────────────────────────────────

void APoseableRetargetActor::FeedPoseToProxy()
{
    if (!PoseableMesh || !RetargetProxyMesh) return;

    USkeletalMesh* SkelMesh = RetargetProxyMesh->GetSkeletalMeshAsset();
    if (!SkelMesh) return;

    UProxyAnimInstance* AnimInst = Cast<UProxyAnimInstance>(
        RetargetProxyMesh->GetAnimInstance());
    if (!AnimInst) return;

    const FReferenceSkeleton& RefSkel = SkelMesh->GetRefSkeleton();
    const int32 NumBones = RefSkel.GetNum();

    // ── Step A: Collect world-space transforms from PoseableMesh ─────────────
    for (int32 i = 0; i < NumBones; i++)
    {
        const FName BoneName = RefSkel.GetBoneName(i);

        if (PoseableMesh->GetBoneIndex(BoneName) != INDEX_NONE)
        {
            // Source data already in world space — read directly
            CachedWorldTransforms[i] = PoseableMesh->GetBoneTransformByName(
                BoneName, EBoneSpaces::WorldSpace);
        }
        else
        {
            // Bone missing in PoseableMesh → fall back to proxy's ref pose
            CachedWorldTransforms[i] = RetargetProxyMesh->GetBoneTransform(i);
        }
    }

    // ── Step B: Convert world space → parent-relative local space ────────────
    // FPoseSnapshot expects LOCAL transforms (each bone relative to its parent).
    // RefSkeleton is always sorted parent-before-child, so forward iteration is safe.

    FPoseSnapshot& Snapshot = AnimInst->ProxyPoseSnapshot;
    Snapshot.SkeletalMeshName = SkelMesh->GetFName();
    Snapshot.bIsValid = true;
    Snapshot.BoneNames.SetNum(NumBones);
    Snapshot.LocalTransforms.SetNum(NumBones);

    for (int32 i = 0; i < NumBones; i++)
    {
        Snapshot.BoneNames[i] = RefSkel.GetBoneName(i);

        const int32 ParentIdx = RefSkel.GetParentIndex(i);

        if (ParentIdx == INDEX_NONE)
        {
            // Root bone — local is relative to the proxy component itself
            Snapshot.LocalTransforms[i] =
                CachedWorldTransforms[i].GetRelativeTransform(
                    RetargetProxyMesh->GetComponentTransform());
        }
        else
        {
            // All other bones — local is relative to their parent's world transform
            Snapshot.LocalTransforms[i] =
                CachedWorldTransforms[i].GetRelativeTransform(
                    CachedWorldTransforms[ParentIdx]);
        }
    }
}