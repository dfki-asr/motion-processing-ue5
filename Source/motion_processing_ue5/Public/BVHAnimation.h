//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)


#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include <Components/PoseableMeshComponent.h>
#include <string>
#include <vector>
#include "Math/Matrix.h" // Assuming Matrix4x4 is already defined
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Joint.h"

// Generated needs to be imported last
#include "BVHAnimation.generated.h"



// Forward declaration of UJoint class
//class UUJoint;

USTRUCT()
struct FAnimFrame {
    GENERATED_USTRUCT_BODY()

    UPROPERTY()
    TArray<FMatrix> data;
};


UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MOTION_PROCESSING_UE5_API UBVHAnimation : public UActorComponent
{
    GENERATED_BODY()

public:
    // Sets default values for this component's properties
    UBVHAnimation();

protected:
    // Called when the game starts
    virtual void BeginPlay() override;

public:


    // Called every frame
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void LoadBVHFile(const FString& FilePath);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void WriteBVHFile(const FString& FilePath);

    //TODO: Make an export Function which exports the animation baked to the current rig to be used in Blender. Check with specific
    // Visualize frame function to apply without baserotations.
    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void WriteBVHFileWithBaseRotationsApplied(const FString& FilePath);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void OnlineWriteStart(const FString& FilePath, int fps);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void OnlineWriteEnd();

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void OnlineWriteLastFrame();

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void RecordBaseRotations(UPoseableMeshComponent* mesh);

    UFUNCTION(BlueprintCallable, Category="MotionProcessing")
    void RescaleBVHSkeleton(UPoseableMeshComponent* mesh);

    UFUNCTION(BlueprintCallable, Category="MotionProcessing")
    void ClearAnimationData();

    UFUNCTION(BlueprintCallable, Category="MotionProcessing")
    void PushNewFrame(UPoseableMeshComponent* mesh);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    int32 GetNumberOfFrames();

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void SetUPoseableMesh(UPoseableMeshComponent* avatar);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void VisualizeFrame(int frame);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void VisualizeFrameWithoutBaseRotations(int frame, bool withLocation);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void ExtractGlobalPositions(FString FilePath, bool& bOutSuccess, FString& OutInfoMessage);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    void SetHeightToBasePosition(float height);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MotionProcessing")
    int Currentframe;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MotionProcessing")
    float FrameTime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MotionProcessing")
    float CorrectionAngle;

    //DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFrameUpdate, int, frame, float, time);
    //UPROPERTY(BlueprintAssignable)
    //FOnFrameUpdate OnFrameUpdate;


    // Helper functions for joint operations
    UJoint* GetJointByID(int id);
    int32 GetJointIDByName(const FString& Name);
    UJoint* GetJointByName(const FString& name);
    TArray<UJoint*> GetChildren(int parentID);
    UJoint* GetParentByID(int jointID);
    FString GetJointName(int jointID);
    TArray<FString> GetNames();
    FString FMatrix2String(FMatrix m);
    TArray<TTuple<FString, int32>> GetJointHierarchy();

    // Other member functions...
    FVector GetGlobalJointPosition(FString& Name, int frame);
    
    FQuat GetGlobalJointRotation(FString& Name, int frame);

    FMatrix GetGlobalJointTransform(FString& Name, int frame);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    FVector GetGlobalJointPosition(int JointID, int frame);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    FQuat GetGlobalJointRotation(int JointID, int frame);

    UFUNCTION(BlueprintCallable, Category = "MotionProcessing")
    FMatrix GetGlobalJointTransform(int JointID, int frame);

    TArray<FVector> GetGlobalJointPositions(int frame);
    TArray<FQuat> GetGlobalJointRotations(int frame);
    TArray<FMatrix> GetGlobalJointTransforms(int frame);

    int GetFrameNumberForTime(float time);

    TArray<TArray<FVector>> GetGlobalJointPositions();
    TArray<TArray<FQuat>> GetGlobalJointRotations();
    TArray<TArray<FMatrix>> GetGlobalJointTransforms();
    TArray<FMatrix> GetGlobalJointTransformsCurrentFrame();


    FVector GetZeroJointPosition(FString& Name);
    FVector GetZeroJointPosition(int JointID);
    FMatrix GetZeroJointTransform(FString& Name);
    FMatrix GetZeroJointTransform(int JointID);
    TArray<FVector> GetZeroPositions();
    TArray<FMatrix> GetZeroTransforms();


    //UPROPERTY FOR TESTS.
    void SetJointPosition(int id, FVector position);
    void SetJointPosition(int id, int frame, FVector position);
    void SetJointPositions(TArray<FVector> positions);
    void SetJointPositions(int frame, TArray<FVector> positions);

    TArray<FMatrix> GetRootLocalTransform(int frame, int referenceframe);
    TArray<FVector> GetRootLocalPositions(int frame, int referenceframe);
    TArray<FVector> GetRootLocalVelocities(int frame, int referenceframe, int pastframe);
    TArray<FVector> GetRootLocalForward(int frame, int referenceframe); // first principle vector of rotation matrix
    TArray<FVector> GetRootLocalUp(int frame, int referenceframe); // second principle vector of rotation matrix

    TArray<FTransform> GetLocalJointTransform(int frame);

    FVector GetCenterOfGravity(int frame);

	TArray<FTransform> GetGlobalTransformsWithBaseRotationApplied(int frame);

    void CalculateLocalTransformsWithBaseRotationsApplied();

protected:
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "MotionProcessing")
    TArray<UJoint*> joints;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "MotionProcessing")
    TArray<FMatrix> zeroPosture;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "MotionProcessing")
    TMap<FString, FQuat> baseRotations;

    UPROPERTY()
    FVector basePosition;

	


    UPROPERTY(EditInstanceOnly, Category = "MotionProcessing")
    TArray<FAnimFrame> frames;
    UPROPERTY(EditInstanceOnly, Category = "MotionProcessing")
    TArray<FAnimFrame> Localframes;

private:
    UPoseableMeshComponent* Avatar;

    TMap<FString, FVector> AvatarOffsets;

    int lastFrame;

    FQuat TryGetBaseRotation(FString name) {
        if (baseRotations.Contains(name)) {
            FQuat* q = baseRotations.Find(name);
            return FQuat(*q);
        }
        else {
            UE_LOG(LogTemp, Error, TEXT("Failed to retrieve base rotation %s"), *name);
            return FQuat::Identity;
        }
    }

    void ParseBVHFile(const FString& FileContent);
    UJoint* ParseUJoint(const TArray<FString>& Lines, int32& LineIndex, int32 CurrentUJointID, int32 ParentID);
    void ParseFrame(const FString& Line);

    void ParseLocalFrame(const FString& Line);

    FString WriteBVHHierarchy();
	FString WriteBakedBVHHierarchy();
    FString WriteUJointData(int32& currentUJointID, FString& jointData, FString& Spaces);
    FString WriteBakedUJointData(int32& currentUJointID, FString& jointData, FString& Spaces);
    FString WriteMotionData();
    FString WriteMotionDataWithBakedAnimation();
    FString WriteMotionFrame(int frame);
    FString WriteMotionFrameWithBaseRotation(TArray<FMatrix> frameMatrix);

    IFileHandle* onlineWriteHandle;

    FMatrix parseLocalTransformMatrix(UJoint* j, TArray<FString>& frame, int& counter);

    FMatrix ParseLocalFrameWithoutConversion(UJoint* j, TArray<FString>& frame, int& counter);
    // Other private members...


    static FString NextLine(int32& LineIndex, const TArray<FString>& Lines) {
        LineIndex++;
        while (LineIndex < Lines.Num() && Lines[LineIndex].TrimStartAndEnd() == "") {
            // jump over empty lines
            LineIndex++;
        }
        if (LineIndex >= Lines.Num()) { return ""; }
        return Lines[LineIndex].TrimStartAndEnd();
    }

    static const TMap<FString, FVector> Axes;



    TArray<float> jointWeights = { 6, 
        6, 6, 6, 6, 4, 4, // 32
        1, 4, 6, 1, // 12
        1, 4, 6, 1, // 12
        6, 6, 5, 2, // 19
        6, 6, 5, 2}; // 19

};