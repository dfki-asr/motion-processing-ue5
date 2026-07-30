//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)

#include "BVHAnimation.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformFileManager.h"
#include "Engine/Engine.h"
#include "AvatarOffset.h"
#include <Kismet/GameplayStatics.h>

/**
We need to remap the axes. BVH assumes a right handed coordinate system. The usual convention is
    Up: Y-axis
    Left: X-Axis
    Forward: Z-Axis

In Unreal there is a left handed coordinate system with
    Up: Z-axis
    Right: Y-axis 
    Forward: X-Axis

Thus, we need to map from BVH to Unreal with: 
    X -> -Y
    Y -> Z
    Z -> X

Additionally, any Quaternion.w must be inverted to map from right to left handed rotations. 

**/

const TMap<FString, FVector> UBVHAnimation::Axes = {
    {"xrotation", FVector::YAxisVector},
    {"yrotation", FVector::ZAxisVector},
    {"zrotation", FVector::XAxisVector}
};

UBVHAnimation::UBVHAnimation()
{
    // Set this component to be initialized when the game starts, and to be ticked every frame.
    PrimaryComponentTick.bCanEverTick = true;

    // ...
}

void UBVHAnimation::BeginPlay()
{
    Super::BeginPlay();

    // ...
}

void UBVHAnimation::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (frames.Num() > 0) {
        if (Currentframe != lastFrame)
            VisualizeFrame(Currentframe);
    }

    // ...
}

void UBVHAnimation::LoadBVHFile(const FString& FilePath) {
    this->ClearAnimationData();
    this->joints.Empty();
    // Check if the FilePath is not empty
    if (FPaths::FileExists(FilePath)) {
        // Read the content of the file
        FString FileContent;
        if (FFileHelper::LoadFileToString(FileContent, *FilePath)) {
            // Print the content of the file
            ParseBVHFile(FileContent);
            CalculateLocalTransformsWithBaseRotationsApplied();
        }
        else {
            // Failed to read the file, print a warning
            UE_LOG(LogTemp, Warning, TEXT("Failed to read the file %s"), *FilePath);
            GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("Failed to read the file"));
        }
    }
    else {
        // FilePath is empty, print a warning
        UE_LOG(LogTemp, Warning, TEXT("FilePath is empty!"));
        GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("FilePath is empty!"));
    }

    UAvatarOffset* avatarOffset = this->GetOwner()->FindComponentByClass<UAvatarOffset>();
    if (avatarOffset) {
        if (avatarOffset->TargetFrame != 0 && !avatarOffset->targetLocationSet) {
            avatarOffset->CalculateOffsetsFromAlignmentTargetForFrame(avatarOffset->TargetFrame, this, FilePath);
        }
    }
}

void UBVHAnimation::WriteBVHFile(const FString& FilePath) {
    if (!FPaths::FileExists(FilePath)) {
        FString content = WriteBVHHierarchy();
        content += WriteMotionData();
        FFileHelper::SaveStringToFile(content, *FilePath);
    }
    else {
        UE_LOG(LogTemp, Warning, TEXT("File already exists empty!"));
    }
}

void UBVHAnimation::WriteBVHFileWithBaseRotationsApplied(const FString& FilePath)
{
    if (!FPaths::FileExists(FilePath)) {
        FString content = WriteBakedBVHHierarchy();
        content += WriteMotionDataWithBakedAnimation();
        FFileHelper::SaveStringToFile(content, *FilePath);
    }
    else {
        UE_LOG(LogTemp, Warning, TEXT("File already exists empty!"));
    }
}

void UBVHAnimation::OnlineWriteStart(const FString& FilePathIn, int fps)
{
    FString FilePath = FilePathIn;
    if (FilePath == "") { FilePath = FPlatformProcess::UserDir() + FString(FGenericPlatformMisc::GetDefaultPathSeparator()) + FString(TEXT("SaveFile.bvh")); }
    if (!FilePath.EndsWith(".bvh")) { FilePath += FString(TEXT(".bvh")); }

    if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*FilePath)) {
        FString currentDT = FDateTime::Now().ToString() + FString(TEXT(".bvh"));
        FilePath = FilePath.Replace(TEXT(".bvh"), *(currentDT));
    }
    this->FrameTime = 1.0 / fps;

    IPlatformFile& file = FPlatformFileManager::Get().GetPlatformFile();
    onlineWriteHandle = file.OpenWrite(*FilePath);
    FString hierarchy = WriteBVHHierarchy();
    onlineWriteHandle->Write((const uint8*)TCHAR_TO_UTF8(*hierarchy), hierarchy.Len());
}

void UBVHAnimation::OnlineWriteEnd()
{
    if (onlineWriteHandle != nullptr) {
        onlineWriteHandle->Flush();
        delete(onlineWriteHandle);
    }
}

void UBVHAnimation::OnlineWriteLastFrame()
{
    if (onlineWriteHandle) {
        FString motionFrame = this->WriteMotionFrame(this->GetNumberOfFrames() - 1);
        onlineWriteHandle->Write((const uint8*)TCHAR_TO_UTF8(*motionFrame), motionFrame.Len());
        onlineWriteHandle->Flush();
    }
    else {
        UE_LOG(LogTemp, Warning, TEXT("Online Write not yet started, not writing any frames here. "));
    }
}

FString UBVHAnimation::WriteBVHHierarchy() {
    FString hierarchy = TEXT("HIERARCHY");
    int32 currentUJointID = 0;
    FString Spaces = TEXT("");
    WriteUJointData(currentUJointID, hierarchy, Spaces);
    hierarchy += LINE_TERMINATOR;
    hierarchy += TEXT("MOTION");
    hierarchy += LINE_TERMINATOR;
    hierarchy += TEXT("Frames: ") + FString::FromInt(frames.Num());
    hierarchy += LINE_TERMINATOR;
    hierarchy += TEXT("Frame Time: ") + FString::SanitizeFloat(this->FrameTime);
    hierarchy += LINE_TERMINATOR;

    return hierarchy;
}

FString UBVHAnimation::WriteBakedBVHHierarchy()
{
    FString hierarchy = TEXT("HIERARCHY");
    int32 currentUJointID = 0;
    FString Spaces = TEXT("");
    WriteBakedUJointData(currentUJointID, hierarchy, Spaces);
    hierarchy += LINE_TERMINATOR;
    hierarchy += TEXT("MOTION");
    hierarchy += LINE_TERMINATOR;
    //Add 1 for Rest Pose
    hierarchy += TEXT("Frames: ") + FString::FromInt(frames.Num() + 1);
    hierarchy += LINE_TERMINATOR;
    hierarchy += TEXT("Frame Time: ") + FString::SanitizeFloat(this->FrameTime);
    hierarchy += LINE_TERMINATOR;

    return hierarchy;
}

FString UBVHAnimation::WriteUJointData(int32& currentUJointID, FString& jointData, FString& Spaces) {
    
    jointData += LINE_TERMINATOR;
    if (currentUJointID == 0) {
        jointData += Spaces  + TEXT("ROOT ");
    }
    else {
        jointData += Spaces + TEXT("JOINT ");
    }
    jointData += joints[currentUJointID]->GetName(); 
    jointData += LINE_TERMINATOR;
    jointData += Spaces + TEXT("{");
    Spaces += TEXT(" ");
    jointData += LINE_TERMINATOR;
    FVector offset = joints[currentUJointID]->GetOffset(); // Reading in Offset has order ZXY
    FString XString = FString::Printf(TEXT("%.6f"), -offset.Y);
    FString YString = FString::Printf(TEXT("%.6f"), offset.Z);
    FString ZString = FString::Printf(TEXT("%.6f"), offset.X);
    FString Offsets = XString + TEXT(" ") + YString + TEXT(" ") + ZString;
    jointData += Spaces + TEXT("OFFSET ") + Offsets;
    jointData += LINE_TERMINATOR;
    TArray<FString> channels = joints[currentUJointID]->GetChannels();
    FString channelsString; 
    
    for (int32 i = 0; i < channels.Num(); ++i)
    {
        // Append each entry to the result string
        // Changes made to have UE rotationalOrder hardcoded. When this is not needed, you can delete this conditional.
        if (channels[i].Contains(TEXT("position"))) {
            FString channel = channels[i];
            channel[0] = FChar::ToUpper(channel[0]); //Transform XYZ to uppercase

            channelsString += channel;

            // Add a space if it's not the last entry
            if (i != channels.Num() - 1)
            {
                channelsString += TEXT(" ");
            }
        }
        else {
            break;
            
        }        
    }
    
    // fixing rotation order to YXZ
    channelsString += TEXT("Yrotation Xrotation Zrotation"); 

    jointData += Spaces + TEXT("CHANNELS ") + FString::FromInt( channels.Num()) + TEXT(" ") + channelsString;
    
  /* // Hip has no childs right now, check if this is right, otherwise hardcode the limbs we need here. 
    if (currentUJointID == 0) {
        currentUJointID++;
        WriteUJointData(currentUJointID, jointData, Spaces);
        currentUJointID = 15;
        WriteUJointData(currentUJointID, jointData, Spaces);
        currentUJointID = 19;
        WriteUJointData(currentUJointID, jointData, Spaces);
    }
    else {�*/
    TArray<int32> ChildrenIDs = joints[currentUJointID]->GetChildrenIDs();
    if (ChildrenIDs.Num() > 0) {
        for (int32 i = 0; i < ChildrenIDs.Num(); ++i)
        {
            currentUJointID = ChildrenIDs[i];
            WriteUJointData(currentUJointID, jointData, Spaces);
        }
    }
    else {
        //Write Endpoint.
        jointData += LINE_TERMINATOR;
        jointData += Spaces + TEXT("End Site");
        jointData += LINE_TERMINATOR;
        jointData += Spaces + TEXT("{");
        Spaces += TEXT(" ");
        jointData += LINE_TERMINATOR;
        FVector endoffset = joints[currentUJointID]->GetEndsite(); // Reading in Endsite has order XYZ
        FString EXString = FString::Printf(TEXT("%.6f"), endoffset.X);
        FString EYString = FString::Printf(TEXT("%.6f"), endoffset.Y);
        FString EZString = FString::Printf(TEXT("%.6f"), endoffset.Z);
        FString ENDOffsets = EXString + TEXT(" ") + EYString + TEXT(" ") + EZString;
        jointData += Spaces + TEXT("OFFSET ") + ENDOffsets;
        jointData += LINE_TERMINATOR;
        Spaces = Spaces.LeftChop(1);
        jointData += Spaces + TEXT("}");
    }
    //}
    jointData += LINE_TERMINATOR;
    Spaces = Spaces.LeftChop(1);
    jointData += Spaces + TEXT("}");
    return jointData;
}

FString UBVHAnimation::WriteBakedUJointData(int32& currentUJointID, FString& jointData, FString& Spaces)
{
    jointData += LINE_TERMINATOR;
    if (currentUJointID == 0) {
        jointData += Spaces + TEXT("ROOT ");
    }
    else {
        jointData += Spaces + TEXT("JOINT ");
    }
    jointData += joints[currentUJointID]->GetName();
    jointData += LINE_TERMINATOR;
    jointData += Spaces + TEXT("{");
    Spaces += TEXT(" ");
    jointData += LINE_TERMINATOR;
	// Instead of the bvh offsets, we apply the base pose transformations as offsets to the joints, 
    // so that the baked animation can be applied to a 
    // T-Pose character in Blender without the need of applying additional base rotations.
    //FVector offset = joints[currentUJointID]->GetOffset(); // Reading in Offset has order ZXY
	FVector offset = AvatarOffsets.Contains(joints[currentUJointID]->GetName()) ? AvatarOffsets[joints[currentUJointID]->GetName()] : joints[currentUJointID]->GetOffset();
    
    FString XString = FString::Printf(TEXT("%.6f"), -offset.Y);
    FString YString = FString::Printf(TEXT("%.6f"), offset.Z);
    FString ZString = FString::Printf(TEXT("%.6f"), offset.X);
    FString Offsets = XString + TEXT(" ") + YString + TEXT(" ") + ZString;
    jointData += Spaces + TEXT("OFFSET ") + Offsets;
    jointData += LINE_TERMINATOR;
    TArray<FString> channels = joints[currentUJointID]->GetChannels();
    FString channelsString;

    for (int32 i = 0; i < channels.Num(); ++i)
    {
        // Append each entry to the result string
        // Changes made to have UE rotationalOrder hardcoded. When this is not needed, you can delete this conditional.
        if (channels[i].Contains(TEXT("position"))) {
            FString channel = channels[i];
            channel[0] = FChar::ToUpper(channel[0]); //Transform XYZ to uppercase

            channelsString += channel;

            // Add a space if it's not the last entry
            if (i != channels.Num() - 1)
            {
                channelsString += TEXT(" ");
            }
        }
        else {
            break;

        }
    }

    // fixing rotation order to YXZ
    channelsString += TEXT("Yrotation Xrotation Zrotation");

    jointData += Spaces + TEXT("CHANNELS ") + FString::FromInt(channels.Num()) + TEXT(" ") + channelsString;

    /* // Hip has no childs right now, check if this is right, otherwise hardcode the limbs we need here.
      if (currentUJointID == 0) {
          currentUJointID++;
          WriteUJointData(currentUJointID, jointData, Spaces);
          currentUJointID = 15;
          WriteUJointData(currentUJointID, jointData, Spaces);
          currentUJointID = 19;
          WriteUJointData(currentUJointID, jointData, Spaces);
      }
      else {�*/
    TArray<int32> ChildrenIDs = joints[currentUJointID]->GetChildrenIDs();
    if (ChildrenIDs.Num() > 0) {
        for (int32 i = 0; i < ChildrenIDs.Num(); ++i)
        {
            currentUJointID = ChildrenIDs[i];
            WriteBakedUJointData(currentUJointID, jointData, Spaces);
        }
    }
    else {
        //Write Endpoint.
        jointData += LINE_TERMINATOR;
        jointData += Spaces + TEXT("End Site");
        jointData += LINE_TERMINATOR;
        jointData += Spaces + TEXT("{");
        Spaces += TEXT(" ");
        jointData += LINE_TERMINATOR;
        FVector endoffset = joints[currentUJointID]->GetEndsite(); // Reading in Endsite has order XYZ
        FString EXString = FString::Printf(TEXT("%.6f"), endoffset.X);
        FString EYString = FString::Printf(TEXT("%.6f"), endoffset.Y);
        FString EZString = FString::Printf(TEXT("%.6f"), endoffset.Z);
        FString ENDOffsets = EXString + TEXT(" ") + EYString + TEXT(" ") + EZString;
        jointData += Spaces + TEXT("OFFSET ") + ENDOffsets;
        jointData += LINE_TERMINATOR;
        Spaces = Spaces.LeftChop(1);
        jointData += Spaces + TEXT("}");
    }
    //}
    jointData += LINE_TERMINATOR;
    Spaces = Spaces.LeftChop(1);
    jointData += Spaces + TEXT("}");
    return jointData;
}

FString UBVHAnimation::WriteMotionData() {
    FString motion = FString(TEXT(""));
    for (int frame = 0; frame < frames.Num(); frame++) {
        motion += WriteMotionFrame(frame);
    }

    return motion;
}

FString UBVHAnimation::WriteMotionDataWithBakedAnimation()
{
    FString motion = FString(TEXT(""));
	//WriteMotionFrame for TPose at start of the file, so that the animation can be applied to a T-Pose character in Blender without the need of applying additional base rotations.
	motion = WriteMotionFrameWithBaseRotation(this->zeroPosture);
    for (int frame = 0; frame < frames.Num(); frame++) {
		TArray<FMatrix> frameMatrix = frames[frame].data;
        motion += WriteMotionFrameWithBaseRotation(frameMatrix);
    }

    return motion;
}

FString UBVHAnimation::WriteMotionFrame(int frame) {
    FString motion = FString(TEXT(""));
    for (int joint = 0; joint < frames[frame].data.Num(); joint++) 
    {

        //Make Global matrix local again. 
        FMatrix globalMat = frames[frame].data[joint];
        FMatrix localMat;

        // Get the transformation matrix for the parent joint in the frame
        if (joints[joint]->GetParentID() >= 0) {
            FMatrix ParentMatrix = frames[frame].data[joints[joint]->GetParentID()];

            // Invert the parent transformation matrix
            FMatrix InverseParentMatrix = ParentMatrix.Inverse();

            // Transform the local matrix by the inverse parent transformation matrix
            localMat = globalMat * InverseParentMatrix;
        }
        else {
            localMat = FMatrix::Identity * globalMat;
        }

        // Write the UJointData by inversing parseLocalTransformMatrix.
        FVector pos = localMat.GetOrigin();
        pos -= joints[joint]->GetOffset();

        // Transform coordinate system back to BVH
        FQuat quatUE = localMat.ToQuat();
        FQuat quat = FQuat::Identity;
        quat.X = -quatUE.Y;
        quat.Y = quatUE.Z;
        quat.Z = quatUE.X;
        quat.W = -quatUE.W;

        // from matrix to YXZ

        FMatrix m = quat.ToMatrix();
        FVector eulerYXZ;
        
        // Implementation adapted from three.js/src/math/Euler.js (MIT License)
        // See THIRD_PARTY_LICENSES.txt for attribution details.
        // START of adapted Code Segment
        // <------------------------------------------------------------------------------------------->
        eulerYXZ.X = FMath::RadiansToDegrees(FMath::Asin(-FMath::Clamp(m.M[2][1], -1.0, 1.0)));
        if (std::abs(m.M[1][2]) < 0.9999999) {
            eulerYXZ.Y = FMath::RadiansToDegrees(FMath::Atan2(m.M[2][0], m.M[2][2]));
            eulerYXZ.Z = FMath::RadiansToDegrees(FMath::Atan2(m.M[0][1], m.M[1][1]));
        }
        else {
            eulerYXZ.Y = FMath::RadiansToDegrees(FMath::Atan2(-m.M[0][2], m.M[0][0]));
            eulerYXZ.Z = 0;
        }
        // <------------------------------------------------------------------------------------------->
        // END of adapted Code Segment

        for (int c = 0; c < joints[joint]->GetChannels().Num(); c++) {
            if (joints[joint]->GetChannels()[c].EndsWith("position")) {
                if (joints[joint]->GetChannels()[c].StartsWith("x"))
                    motion += FString::Printf(TEXT("%.6f"), -pos.Y) + TEXT(" "); //X in bvh corresponds to Unreal -Y
                else if (joints[joint]->GetChannels()[c].StartsWith("y"))
                    motion += FString::Printf(TEXT("%.6f"), pos.Z) + TEXT(" "); // Y in bvh corresponds to Z in Unreal
                else if (joints[joint]->GetChannels()[c].StartsWith("z"))
                    motion += FString::Printf(TEXT("%.6f"), pos.X) + TEXT(" "); // Z in bvh corresponds to X in Unreal
            }
            else {
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.Y) + TEXT(" ");
                c++;
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.X) + TEXT(" ");
                c++;
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.Z) + TEXT(" ");
            }
        }
    }
    motion += LINE_TERMINATOR;
    return motion;
}

/// <summary>
/// TODO: Fix this
/// This may not work as intended. 
/// Import in Blender is broken the same way.
/// While the animation is correctly imported in our Prototype, the rest pose in Blender is not correct, resulting in a mismatch between exported fbx animation and our rig.
/// </summary>
/// <param name="frame"></param>
/// <returns></returns>
FString UBVHAnimation::WriteMotionFrameWithBaseRotation(TArray<FMatrix> frameMatrix)
{
    /*
    FString motion = FString(TEXT(""));
    for (int joint = 0; joint < frames[frame].data.Num(); joint++)
    {
        FString jointName = joints[joint]->GetName();

        // ── Helper lambda: returns the base-rotation-baked global matrix
        //    for any joint index, mirroring the visualisation step:
        //    animRotation * baseRotation
        auto GetBakedGlobalMat = [&](int idx) -> FMatrix
            {
                FMatrix raw = frames[frame].data[idx];
                FQuat baseRot = TryGetBaseRotation(joints[idx]->GetName());
                FQuat baked = raw.ToQuat() * baseRot;
                FMatrix result = FRotationMatrix::Make(baked);
                result.SetOrigin(raw.GetOrigin());   // translation unchanged
                return result;
            };

        FMatrix globalMat = GetBakedGlobalMat(joint);
        FMatrix localMat;

        if (joints[joint]->GetParentID() >= 0)
        {
            //Conversion wrong
            // Parent must use the same baked matrix so the local-space
            // decomposition is consistent.
            FMatrix bakedParent = GetBakedGlobalMat(joints[joint]->GetParentID());
            FMatrix InverseParentMatrix = bakedParent.Inverse();
            localMat = globalMat * InverseParentMatrix;
            

        }
        else
        {
            localMat = globalMat;
        }

        

        // Write the UJointData by inversing parseLocalTransformMatrix.
        FVector pos = localMat.GetOrigin();

        //Apply Offsets of our own Avatar instead of bvh ones.
        FVector offset = this->AvatarOffsets[jointName];
        pos -= offset;*/

    FString motion = FString(TEXT(""));

    // Pre-calculate the correct Baked Global Matrices for this frame
    TArray<FMatrix> BakedGlobalMatrices;
    BakedGlobalMatrices.SetNumUninitialized(frameMatrix.Num());

    for (int joint = 0; joint < frameMatrix.Num(); joint++)
    {
        FString jointName = joints[joint]->GetName();
        FMatrix raw = frameMatrix[joint];
        
        FQuat baseRot = TryGetBaseRotation(jointName);
        FQuat bakedRot = raw.ToQuat() * baseRot;

        FMatrix resultMat = FRotationMatrix::Make(bakedRot);

        int parentID = joints[joint]->GetParentID();
        if (parentID >= 0)
        {
            FVector localOffset = AvatarOffsets.Contains(jointName) ? AvatarOffsets[jointName] : joints[joint]->GetOffset();
            FVector newGlobalPos = BakedGlobalMatrices[parentID].TransformPosition(localOffset);
            resultMat.SetOrigin(newGlobalPos);
        }
        else
        {
            resultMat.SetOrigin(raw.GetOrigin());
        }

        BakedGlobalMatrices[joint] = resultMat;
    }

    for (int joint = 0; joint < frameMatrix.Num(); joint++)
    {
        FString jointName = joints[joint]->GetName();
        
        // Use our rebuilt matrices
        FMatrix globalMat = BakedGlobalMatrices[joint];
        FMatrix localMat;

        if (joints[joint]->GetParentID() >= 0)
        {
            FMatrix bakedParent = BakedGlobalMatrices[joints[joint]->GetParentID()];
            FMatrix InverseParentMatrix = bakedParent.Inverse();
            localMat = globalMat * InverseParentMatrix;
        }
        else
        {
            localMat = globalMat;
        }

        // Because we rebuilt the matrices using AvatarOffsets, 
        // localMat.GetOrigin() will naturally yield AvatarOffsets!
        FVector pos = localMat.GetOrigin();

        // Apply Offsets of our own Avatar
        FVector offset = this->AvatarOffsets.Contains(jointName) ? this->AvatarOffsets[jointName] : FVector::ZeroVector;
        pos -= offset; // This successfully zeros out translation for limb bones, leaving only root motion

        // Transform coordinate system back to BVH
        FQuat quatUE = localMat.ToQuat();
        FQuat quat = FQuat::Identity;
        quat.X = -quatUE.Y;
        quat.Y = quatUE.Z;
        quat.Z = quatUE.X;
        quat.W = -quatUE.W;

        // from matrix to YXZ

        FMatrix m = quat.ToMatrix();
        FVector eulerYXZ;

        // Implementation adapted from three.js/src/math/Euler.js (MIT License)
        // See THIRD_PARTY_LICENSES.txt for attribution details.
        // START of adapted Code Segment
        // <------------------------------------------------------------------------------------------->
        eulerYXZ.X = FMath::RadiansToDegrees(FMath::Asin(-FMath::Clamp(m.M[2][1], -1.0, 1.0)));
        if (std::abs(m.M[1][2]) < 0.9999999) {
            eulerYXZ.Y = FMath::RadiansToDegrees(FMath::Atan2(m.M[2][0], m.M[2][2]));
            eulerYXZ.Z = FMath::RadiansToDegrees(FMath::Atan2(m.M[0][1], m.M[1][1]));
        }
        else {
            eulerYXZ.Y = FMath::RadiansToDegrees(FMath::Atan2(-m.M[0][2], m.M[0][0]));
            eulerYXZ.Z = 0;
        }
        // <------------------------------------------------------------------------------------------->
        // END of adapted Code Segment

        for (int c = 0; c < joints[joint]->GetChannels().Num(); c++) {
            if (joints[joint]->GetChannels()[c].EndsWith("position")) {
                if (joints[joint]->GetChannels()[c].StartsWith("x"))
                    motion += FString::Printf(TEXT("%.6f"), -pos.Y) + TEXT(" "); //X in bvh corresponds to Unreal -Y
                else if (joints[joint]->GetChannels()[c].StartsWith("y"))


                    motion += FString::Printf(TEXT("%.6f"), pos.Z) + TEXT(" "); // Y in bvh corresponds to Z in Unreal
                else if (joints[joint]->GetChannels()[c].StartsWith("z"))
                    motion += FString::Printf(TEXT("%.6f"), pos.X) + TEXT(" "); // Z in bvh corresponds to X in Unreal
            }
            else {
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.Y) + TEXT(" ");
                c++;
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.X) + TEXT(" ");
                c++;
                motion += FString::Printf(TEXT("%.6f"), eulerYXZ.Z) + TEXT(" ");
            }
        }
    }
    motion += LINE_TERMINATOR;
    return motion;
}

void UBVHAnimation::ParseBVHFile(const FString& FileContent) {
    // Split the file content by lines
    TArray<FString> Lines;
    FileContent.ParseIntoArrayLines(Lines);

    // Initialize variables for parsing
    int32 CurrentUJointID = 0;
    int32 ParentID = -1;
    int32 LineIndex = 0; // Line 0 contains HIERARCHY and can be disregarded

    FString Line;
    // Parse joint hierarchy
    while (LineIndex < Lines.Num()) {
        Line = UBVHAnimation::NextLine(LineIndex, Lines);

        if (Line.StartsWith("ROOT") || Line.StartsWith("JOINT")) {
            // Create new joint
            UJoint* NewUJoint = ParseUJoint(Lines, LineIndex, CurrentUJointID, ParentID);
            joints.Add(NewUJoint);

            // Build Zero Posture
            FMatrix TzeroPosture = FMatrix::Identity;
            FVector offset = FVector(0,0,0);
            offset += NewUJoint->GetOffset();
            TzeroPosture.SetOrigin(offset);
            if (ParentID >= 0) {
                TzeroPosture = TzeroPosture * this->zeroPosture[ParentID];
            }
            this->zeroPosture.Add(TzeroPosture);

            ParentID = NewUJoint->GetID(); // set new joint as parent
            CurrentUJointID++;
        } else if (Line.StartsWith("}")) {
            // joint is closing, set parent to joints parent
            ParentID = this->GetJointByID(ParentID)->GetParentID(); // get the current parents parent. 
        }
        else if (Line.StartsWith("MOTION")) {
            break;
        }
        else {
            UE_LOG(LogTemp, Error, TEXT("There was an unknown tag while parsing the BVH hierarchy *s"), *Line);
            break;
        }
    }
    FString s = "";
    for (int i = 0; i <= 10; i++) {
        for (int j = 0; j <= 10; j++) {
            float v = FMath::Atan2(i * 0.1, j * 0.1);
            s.Append(FString::Printf(TEXT("%.3f, %.3f: %.3f\n"), i * 0.1, j * 0.1, v));
        }
    }
    Line = UBVHAnimation::NextLine(LineIndex, Lines); // Frames: 123
    Line = UBVHAnimation::NextLine(LineIndex, Lines); // Frame Time: ...
    TArray<FString> Tokens;
    Line.TrimStartAndEnd().ParseIntoArray(Tokens, TEXT(": "));
    this->FrameTime = FCString::Atof(*Tokens[1]);

    // Parse Motion Data
    while (LineIndex < Lines.Num() - 1) {
        Line = UBVHAnimation::NextLine(LineIndex, Lines);
        ParseFrame(Line);
		//ParseLocalFrame(Line);
    }
    GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("BVH File parsed"));
    Currentframe = 0;
    lastFrame = -1;
}


void UBVHAnimation::ParseFrame(const FString& Line) {
    TArray<FString> Tokens;
    Line.ParseIntoArray(Tokens, TEXT(" "));
    int counter = 0;
    TArray<FMatrix> frame;

    //FMatrix axisCorrectionMatrix = FRotationMatrix(FRotator(0, CorrectionAngle, 0));
    for (int i = 0; i < this->joints.Num(); i++) {
        FMatrix mat = parseLocalTransformMatrix(this->joints[i], Tokens, counter);

        // Apply Offset in Parsing of local Hip data.
        UAvatarOffset* Aoffset = this->GetOwner()->FindComponentByClass<UAvatarOffset>();
        
        if (i == 0 && Aoffset) {
            if (Aoffset->TargetFrame == 0) { // little hack to init BVHAnimation again.
                Aoffset->CalculateOffetsFromAlignmentTarget();
                Aoffset->RepositionAndRotationAroundOffset(&mat);
            }
            else {
                if (Aoffset->targetLocationSet)
                    Aoffset->RepositionAndRotationAroundOffset(&mat);
            }
        }
        if (this->joints[i]->GetParentID() >= 0) {
            mat = mat * frame[this->joints[i]->GetParentID()]; // right hand first, opposite to Unity
        }
        frame.Add(mat);
    }
    FAnimFrame _frame = FAnimFrame();
    _frame.data = frame;
    this->frames.Add(_frame);
}

/// <summary>
/// Create Local Frame Array to be used to send to Retargeting Services.
/// </summary>
/// <param name="Line"></param>
void UBVHAnimation::ParseLocalFrame(const FString& Line)
{
    TArray<FString> Tokens;
    Line.ParseIntoArray(Tokens, TEXT(" "));
    int counter = 0;
    TArray<FMatrix> frame;

    //FMatrix axisCorrectionMatrix = FRotationMatrix(FRotator(0, CorrectionAngle, 0));
    for (int i = 0; i < this->joints.Num(); i++) {
        //TODO: Maybe it is not enough to store the local frames from bvh -> Might be needed to localize frames after Baserotations.
        FMatrix mat = ParseLocalFrameWithoutConversion(this->joints[i], Tokens, counter);

        //TODO: Look if Offsets are needed in this case.
        //UAvatarOffset* Aoffset = this->GetOwner()->FindComponentByClass<UAvatarOffset>();      

        frame.Add(mat);
    }
    FAnimFrame _frame = FAnimFrame();
    _frame.data = frame;
    this->Localframes.Add(_frame);
}



FMatrix UBVHAnimation::parseLocalTransformMatrix(UJoint* j, TArray<FString>& frame, int& counter) {
    FVector trans = FVector(0, 0, 0);
    FQuat rot = FQuat::Identity;
    for (int i = 0; i < j->GetChannels().Num(); i++) {
        if (j->GetChannels()[i].EndsWith("position")) {
            if (j->GetChannels()[i].StartsWith("x")) trans.Y = -FCString::Atof(*frame[counter]);
            else if (j->GetChannels()[i].StartsWith("y")) trans.Z = FCString::Atof(*frame[counter]);
            else if (j->GetChannels()[i].StartsWith("z")) trans.X = FCString::Atof(*frame[counter]);
        }
        else {
            float val = FCString::Atof(*frame[counter]);
            if (j->GetChannels()[i].StartsWith("x")) val = -val;
            rot = FQuat(UBVHAnimation::Axes[j->GetChannels()[i]], FMath::DegreesToRadians(val)) * rot; // right first then left, opposite of Unity
        }
        counter++;
    }
    rot.W = -rot.W;
    rot.Normalize();
    trans += j->GetOffset();
    FMatrix mat = rot.ToMatrix();
    mat.SetOrigin(trans);
    return mat;
}

FMatrix UBVHAnimation::ParseLocalFrameWithoutConversion(UJoint* j, TArray<FString>& frame, int& counter)
{
    FVector trans = FVector(0, 0, 0);
    FQuat rot = FQuat::Identity;
    for (int i = 0; i < j->GetChannels().Num(); i++) {
        if (j->GetChannels()[i].EndsWith("position")) {
            if (j->GetChannels()[i].StartsWith("x")) trans.Y = -FCString::Atof(*frame[counter]);
            else if (j->GetChannels()[i].StartsWith("y")) trans.Z = FCString::Atof(*frame[counter]);
            else if (j->GetChannels()[i].StartsWith("z")) trans.X = FCString::Atof(*frame[counter]);
        }
        else {
            float val = FCString::Atof(*frame[counter]);
            if (j->GetChannels()[i].StartsWith("x")) val = -val;
            rot = FQuat(UBVHAnimation::Axes[j->GetChannels()[i]], FMath::DegreesToRadians(val)) * rot; // right first then left, opposite of Unity
        }
        counter++;
    }
    //rot.W = -rot.W;
    rot.Normalize();
    
    trans += j->GetOffset();
    FMatrix mat = rot.ToMatrix();

    // Reducing Translation scale to avoid avatar jumping around in scene. for LiveLink
    mat.SetOrigin(trans /100);
    return mat;
}




UJoint* UBVHAnimation::ParseUJoint(const TArray<FString>& Lines, int32& LineIndex, int32 CurrentUJointID, int32 ParentID) {

    // Parse joint name
    FString UJointName = Lines[LineIndex].TrimStartAndEnd().RightChop(5).TrimStartAndEnd(); // Remove "JOINT" and trim whitespace

    // Parse joint offset
    UBVHAnimation::NextLine(LineIndex, Lines); 
    FString Line = UBVHAnimation::NextLine(LineIndex, Lines); // jump over {
    FVector Offset;            
    TArray<FString> Channels; // could be 3 or 6

    while (Line.StartsWith("OFFSET") || Line.StartsWith("CHANNELS")) {
        // order is not necessarily offset / channels, but could be channels/offset
        if (Line.StartsWith("OFFSET")) {
            TArray<FString> OffsetTokens;
            Line.RightChop(7).TrimStartAndEnd().ParseIntoArray(OffsetTokens, TEXT(" "));
            //Offset = FVector(FCString::Atof(*OffsetTokens[0]), FCString::Atof(*OffsetTokens[1]), FCString::Atof(*OffsetTokens[2]));
            Offset = FVector(FCString::Atof(*OffsetTokens[2]), -FCString::Atof(*OffsetTokens[0]), FCString::Atof(*OffsetTokens[1]));
        }
        else if (Line.StartsWith("CHANNELS")) {
            Line.RightChop(8).TrimStartAndEnd().ToLower().ParseIntoArray(Channels, TEXT(" ")); 
            Channels.RemoveAll([=](FString val) {return !(val.Contains("position") || val.Contains("rotation")); });
            // we need the full text to differentiate translation and rotation channels!
        }
        Line = UBVHAnimation::NextLine(LineIndex, Lines);
    }
    
    // Create new joint
    UJoint* NewUJoint = UJoint::Make(CurrentUJointID, TCHAR_TO_UTF8(*UJointName), Offset, Channels, ParentID);
    
    // add to child list
    if (ParentID >= 0) {
        this->GetJointByID(ParentID)->AddChildID(CurrentUJointID);
    }

    // Check for EndSite
    if (Line.StartsWith("End Site") || Line.StartsWith("END SITE")) {
        // parse End Site
        Line = UBVHAnimation::NextLine(LineIndex, Lines);
        Line = UBVHAnimation::NextLine(LineIndex, Lines); // jump over {
        TArray<FString> OffsetTokens;
        Line.RightChop(7).TrimStartAndEnd().ParseIntoArray(OffsetTokens, TEXT(" "));
        NewUJoint->SetEndSite(FVector(FCString::Atof(*OffsetTokens[0]), FCString::Atof(*OffsetTokens[1]), FCString::Atof(*OffsetTokens[2])));
        Line = UBVHAnimation::NextLine(LineIndex, Lines); // jump over }
    }
    else {
        LineIndex--; // jump one line back to start at the new joint again. 
    }

    return NewUJoint;
}

int32 UBVHAnimation::GetNumberOfFrames() {
    return frames.Num();
}

void UBVHAnimation::SetUPoseableMesh(UPoseableMeshComponent* avatar)
{
    this->Avatar = avatar;
}

void UBVHAnimation::VisualizeFrame(int frame) {

    //For debuggin Setting Frame to stop.
    //frame = this->GetOwner()->GetComponentByClass<UAvatarOffset>()->TargetFrame;


    // Visualize the specified frame on the mesh
    if (frame < frames.Num()) {
        FVector origin = this->frames[frame].data[0].GetOrigin();
		FVector zeroOrigin = this->frames[0].data[0].GetOrigin();
        double deltaHeight = origin.Z - zeroOrigin.Z;

        double heightcorrection = abs(this->basePosition.Z / zeroOrigin.Z);

        //A: Instead of B - we set the actorlocation here one time. Here no heightcorrection is used. 
        // Commenting out the whole B block results in just rotations being used and the Avatar being placed at the correct position.
        // 
        Avatar->GetOwner()->SetActorLocation(FVector(origin.X + this->basePosition.X, origin.Y + this->basePosition.Y, deltaHeight + this->basePosition.Z), false, nullptr, ETeleportType::None);
        
        // End A

        FVector rHip = this->frames[frame].data[15].GetOrigin();
        FVector lHip = this->frames[frame].data[19].GetOrigin();
        FVector hDir = rHip - lHip;
        FVector forward = hDir.Cross(FVector::UpVector);
        Avatar->GetOwner()->SetActorRotation(forward.Rotation().Quaternion(), ETeleportType::None);
        
        for (int i = 0; i < this->joints.Num(); i++) {
            FString jointname = this->joints[i]->GetName();
            FQuat baseRotation = TryGetBaseRotation(jointname);
            FQuat animRotation = this->frames[frame].data[i].ToQuat();
            //if (jointname == TEXT("Hips"))
            //    jointname = TEXT("Avatar");
            Avatar->SetBoneRotationByName(FName(jointname), FRotator(animRotation * baseRotation), EBoneSpaces::WorldSpace);
            FVector jointpos = this->frames[frame].data[i].GetOrigin();

            //B: Instead of A - we set the actorlocation in case of hip bone and multiply by the heightfactor to get the correct height. 
            /*if (i == 0) {
                Avatar->GetOwner()->SetActorLocation(FVector(jointpos.X + this->basePosition.X, jointpos.Y + this->basePosition.Y, deltaHeight + this->basePosition.Z * heightcorrection ));
            }
            else {
                Avatar->SetBoneLocationByName(FName(jointname), jointpos + this->basePosition , EBoneSpaces::WorldSpace);
            }
            */
            // End B.
            
            //mesh->SetBoneRotationByName(FName(this->joints[i]->GetName()), FRotator(baseRotation), EBoneSpaces::WorldSpace);
        }
        lastFrame = frame;
        Currentframe = frame;
        //OnFrameUpdate.Broadcast(frame, frame * this->FrameTime);
    }
}

void UBVHAnimation::VisualizeFrameWithoutBaseRotations(int frame, bool withLocation)
{
    //For debuggin Setting Frame to stop.
    //frame = this->GetOwner()->GetComponentByClass<UAvatarOffset>()->TargetFrame;


    // Visualize the specified frame on the mesh
    if (frame < frames.Num()) {

        for (int i = 0; i < this->joints.Num(); i++) {
            FString jointname = this->joints[i]->GetName();
         
            FQuat animRotation = this->frames[frame].data[i].ToQuat();
            //if (jointname == TEXT("Hips"))
            //    jointname = TEXT("Avatar");
            Avatar->SetBoneRotationByName(FName(jointname), FRotator(animRotation), EBoneSpaces::WorldSpace);
            FVector jointpos = this->frames[frame].data[i].GetOrigin();
            
            //B: Instead of A - we set the actorlocation in case of hip bone and multiply by the heightfactor to get the correct height. 
            
            if(withLocation)
                Avatar->SetBoneLocationByName(FName(jointname), jointpos + this->basePosition, EBoneSpaces::WorldSpace);
            
            
            // End B.

            //mesh->SetBoneRotationByName(FName(this->joints[i]->GetName()), FRotator(baseRotation), EBoneSpaces::WorldSpace);
        }
        lastFrame = frame;
        Currentframe = frame;
        //OnFrameUpdate.Broadcast(frame, frame * this->FrameTime);
    }
}

FString UBVHAnimation::FMatrix2String(FMatrix m) {
    FString MatrixString;
    for (int32 Col = 0; Col < 4; ++Col)
    {
        for (int32 Row = 0; Row < 4; ++Row)
        {
            MatrixString += FString::SanitizeFloat(m.M[Row][Col]);
            if (!(Row == 3 && Col == 3)) // No comma at the end
            {
                MatrixString += TEXT(",");
            }
        }
    }
    return MatrixString;
}

TArray<TTuple<FString, int32>> UBVHAnimation::GetJointHierarchy()
{
	TArray<TTuple<FString, int32>> hierarchy;
    for (UJoint* joint : joints)
    {
		hierarchy.Add(MakeTuple(joint->GetName(), joint->GetParentID()));
	}
    return hierarchy;
}

void UBVHAnimation::ExtractGlobalPositions(FString FilePath, bool& bOutSuccess, FString& OutInfoMessage) {
    FString jointList = "";
    FString jointData = "";
    FString infoFilePath = FilePath + "_info.txt";
    FString dataFilePath = FilePath + "_data.txt";

    //Get all joint names and there number
    for (int n = 0; n < this->joints.Num(); n++) {
        FString jointname = this->joints[n]->GetName();
        jointList = jointList + FString::FromInt(n) + "_" + jointname + "\n";
    }
    //Write the names into an info file and return if not successful
    if (!FFileHelper::SaveStringToFile(jointList, *infoFilePath)) {
        bOutSuccess = false;
        OutInfoMessage = FString::Printf(TEXT("Failed to write info txt."), *infoFilePath);
        return;
    }
    OutInfoMessage = FString::Printf(TEXT("Info File Success."), *infoFilePath);

    //Iterate through all frames and get the positional values of each joint
    for (int frame = 0; frame < frames.Num(); frame++) {
        VisualizeFrame(frame);
        FTransform rootTransform = Avatar->GetOwner()->GetActorTransform();
        jointData += this->FMatrix2String(rootTransform.Inverse().ToMatrixNoScale());
        jointData += TEXT(",") + this->FMatrix2String(rootTransform.ToMatrixNoScale());

        for (int i = 0; i < this->joints.Num(); i++) {
            FTransform t = Avatar->GetBoneTransformByName(FName(this->joints[i]->GetName()), EBoneSpaces::WorldSpace);
            jointData += TEXT(",") + this->FMatrix2String(t.ToMatrixNoScale());
        }
        jointData += "\n";
    }
    //Write the data into a data file and return if not succesful
    if (!FFileHelper::SaveStringToFile(jointData, *dataFilePath)) {
        bOutSuccess = false;
        OutInfoMessage = FString::Printf(TEXT("Failed to write data txt."), *dataFilePath);
        return;
    }
    OutInfoMessage = FString::Printf(TEXT("Data File Success."), *dataFilePath);

}
void UBVHAnimation::SetHeightToBasePosition(float height)
{
	this->basePosition.Z += height;
}


void UBVHAnimation::PushNewFrame(UPoseableMeshComponent* mesh) {
    TArray<FMatrix> newFrame; 
    for (int i = 0; i < this->joints.Num(); i++) {
        FQuat baseRotation = TryGetBaseRotation(this->joints[i]->GetName());
        FQuat rotation = FQuat(mesh->GetBoneRotationByName(FName(this->joints[i]->GetName()), EBoneSpaces::ComponentSpace));
        FVector pos = mesh->GetBoneLocationByName(FName(this->joints[i]->GetName()), EBoneSpaces::ComponentSpace);

        FQuat animRotation =rotation * baseRotation.Inverse();
        FMatrix transform = animRotation.ToMatrix();
        transform.SetOrigin(pos);
        newFrame.Add(transform);
    }
    FAnimFrame _frame = FAnimFrame();
    _frame.data = newFrame;
    this->frames.Add(_frame);
}

void UBVHAnimation::RescaleBVHSkeleton(UPoseableMeshComponent* mesh) {
    for (int i = 0; i < this->joints.Num(); i++) {
        FVector pos = mesh->GetBoneLocationByName(FName(this->joints[i]->GetName()), EBoneSpaces::WorldSpace);
        int parentId = this->joints[i]->GetParentID();
        if (parentId >= 0) {
            FVector parentPos = mesh->GetBoneLocationByName(FName(this->joints[parentId]->GetName()), EBoneSpaces::WorldSpace);
            float dist = (parentPos - pos).Length();
            this->joints[i]->SetNewScale(dist);
        }
    }
}


void UBVHAnimation::RecordBaseRotations(UPoseableMeshComponent* mesh) {
    TArray<FName> BoneNames;
    mesh->GetBoneNames(BoneNames);
    for (int i = 0; i < BoneNames.Num(); i++) {
        this->baseRotations.Add(BoneNames[i].ToString(), FQuat(mesh->GetBoneRotationByName(BoneNames[i], EBoneSpaces::WorldSpace)));
        //For Baking the Animation to an Avatar, we need to store the Avataroffsets to override the original Offsets.
        
        // This approach did yield good results when applying the Animation back to the target.
        FName ParentBoneName = mesh->GetParentBone(BoneNames[i]);
        if (ParentBoneName != NAME_None && !(BoneNames[i] == "Hips")) {

            // 1. Get pure World locations in absolute Unreal units (cm)
            FVector ChildWorldLoc = mesh->GetBoneLocationByName(BoneNames[i], EBoneSpaces::WorldSpace);
            FVector ParentWorldLoc = mesh->GetBoneLocationByName(ParentBoneName, EBoneSpaces::WorldSpace);

            // 2. Get the Parent's pure World Rotation
            FQuat ParentWorldRot = mesh->GetBoneRotationByName(ParentBoneName, EBoneSpaces::WorldSpace).Quaternion();

            // 3. Find the directional vector from parent to child in World Space
            FVector WorldDirection = ChildWorldLoc - ParentWorldLoc;

            // 4. Un-rotate the vector to map it into the Parent's Local Space (ignoring scale!)
            FVector LocalOffset = ParentWorldRot.Inverse() * WorldDirection;

            this->AvatarOffsets.Add(BoneNames[i].ToString(), LocalOffset);
        }
        else {
            this->AvatarOffsets.Add(BoneNames[i].ToString(), FVector::ZeroVector);
        }
        
        /*
        FName ParentBoneName = mesh->GetParentBone(BoneNames[i]);
        if (ParentBoneName != NAME_None && !(BoneNames[i] == "Hips")) {
            // Get World transforms
            FTransform BoneWorld = mesh->GetBoneTransformByName(BoneNames[i], EBoneSpaces::WorldSpace);
            FTransform ParentWorld = mesh->GetBoneTransformByName(ParentBoneName, EBoneSpaces::WorldSpace);

            // Extract the LOCAL transform of the bone relative to its parent
            FTransform LocalTransform = BoneWorld.GetRelativeTransform(ParentWorld);
            this->AvatarOffsets.Add(BoneNames[i].ToString(), LocalTransform.GetLocation());
        }
        else {
            this->AvatarOffsets.Add(BoneNames[i].ToString(), FVector::ZeroVector);
        }
        */
        
        /*
		FVector BoneGlobalLoc = mesh->GetBoneLocationByName(BoneNames[i], EBoneSpaces::WorldSpace);
		FName ParentBoneName = mesh->GetParentBone(BoneNames[i]);
        if (ParentBoneName != NAME_None && !(BoneNames[i] == "Hips")) {
			FVector ParentBoneGlobalLoc = mesh->GetBoneLocationByName(ParentBoneName, EBoneSpaces::WorldSpace);
			FVector Offset = BoneGlobalLoc - ParentBoneGlobalLoc;
            this->AvatarOffsets.Add(BoneNames[i].ToString(), Offset);
        }
        else {
            this->AvatarOffsets.Add(BoneNames[i].ToString(), FVector::ZeroVector);
        }*/
    }
    this->basePosition = this->GetOwner()->GetActorLocation();
    //mesh->SetBoneRotationByName()
}



UJoint* UBVHAnimation::GetJointByID(int id) {
    // Search for the joint by ID
    for (UJoint* joint : joints) {
        if (joint->GetID() == id) {
            return joint; // Return the joint if found
        }
    }
    return nullptr; // Return nullptr if joint with specified ID is not found
}

int32 UBVHAnimation::GetJointIDByName(const FString& Name) {
    for (const UJoint* UJoint : joints) {
        FString jointname = UJoint->GetName();
        if (jointname.Equals(Name, ESearchCase::IgnoreCase)) {
            return UJoint->GetID();
        }
    }
    return -1; // Return -1 if joint not found
}

UJoint* UBVHAnimation::GetJointByName(const FString& name) {
    // Search for the joint by name
    for (UJoint* joint : joints) {
        if (joint->GetName() == name) {
            return joint; // Return the joint if found
        }
    }
    return nullptr; // Return nullptr if joint with specified name is not found
}

TArray<UJoint*> UBVHAnimation::GetChildren(int parentID) {
    TArray<UJoint*> children;
    // Search for children of the joint with specified parentID
    for (UJoint* joint : joints) {
        if (joint->GetParentID() == parentID) {
            children.Add(joint); // Add child to the list
        }
    }
    return children;
}

UJoint* UBVHAnimation::GetParentByID(int jointID) {
    // Search for the joint by ID
    for (UJoint* joint : joints) {
        if (joint->GetID() == jointID) {
            return UBVHAnimation::GetJointByID(joint->GetParentID()); // Return the joint if found
        }
    }
    return nullptr; // Return nullptr if joint with specified ID is not found
}

FString UBVHAnimation::GetJointName(int jointID)
{
    return this->GetJointByID(jointID)->GetName();
}

TArray<FString> UBVHAnimation::GetNames()
{
    TArray<FString> jointnames;
    for (int i = 0; i < joints.Num(); i++) {
        jointnames.Add(joints[i]->GetName());
    }
    return jointnames;
}

TArray<FVector> UBVHAnimation::GetGlobalJointPositions(int frame)
{
    TArray<FVector> jointPositionsPerFrame; 
    for (int i = 0; i < joints.Num(); i++) {
        jointPositionsPerFrame.Add(this->GetGlobalJointPosition(i, frame));
    }
    return jointPositionsPerFrame;
}

TArray<FQuat> UBVHAnimation::GetGlobalJointRotations(int frame)
{
    TArray<FQuat> jointQuaternionsPerFrame;
    for (int i = 0; i < joints.Num(); i++) {
        jointQuaternionsPerFrame.Add(this->GetGlobalJointRotation(i, frame));
    }
    return jointQuaternionsPerFrame;
}

TArray<FMatrix> UBVHAnimation::GetGlobalJointTransforms(int frame)
{
    TArray<FMatrix> jointTransformsPerFrame;
    for (int i = 0; i < joints.Num(); i++) {
        jointTransformsPerFrame.Add(this->GetGlobalJointTransform(i, frame));
    }
    return jointTransformsPerFrame;
}

TArray<TArray<FVector>> UBVHAnimation::GetGlobalJointPositions()
{
    TArray<TArray<FVector>> allJointPositions;
    for (int f = 0; f < this->frames.Num(); f++) {
        allJointPositions.Add(this->GetGlobalJointPositions(f));
    }
    return allJointPositions;
}

TArray<TArray<FQuat>> UBVHAnimation::GetGlobalJointRotations()
{
    TArray<TArray<FQuat>> allJointRotations;
    for (int f = 0; f < this->frames.Num(); f++) {
        allJointRotations.Add(this->GetGlobalJointRotations(f));
    }
    return allJointRotations;

}

TArray<TArray<FMatrix>> UBVHAnimation::GetGlobalJointTransforms()
{
    TArray<TArray<FMatrix>> allJointTransforms;
    for (int f = 0; f < this->frames.Num(); f++) {
        allJointTransforms.Add(this->GetGlobalJointTransforms(f));
    }
    return allJointTransforms;
}

TArray<FMatrix> UBVHAnimation::GetGlobalJointTransformsCurrentFrame()
{
    return this->GetGlobalJointTransforms(this->Currentframe);
}

FVector UBVHAnimation::GetGlobalJointPosition(FString& Name, int frame) { return this->GetGlobalJointPosition(this->GetJointIDByName(Name), frame); }
FQuat UBVHAnimation::GetGlobalJointRotation(FString& Name, int frame) { return this->GetGlobalJointRotation(this->GetJointIDByName(Name), frame); }
FMatrix UBVHAnimation::GetGlobalJointTransform(FString& Name, int frame) { return this->GetGlobalJointTransform(this->GetJointIDByName(Name), frame); }


FVector UBVHAnimation::GetZeroJointPosition(FString& Name) { int jointID = this->GetJointIDByName(Name); return this->GetZeroJointPosition(jointID); }

FVector UBVHAnimation::GetGlobalJointPosition(int UJointID, int frame)
{
    return this->frames[frame].data[UJointID].GetOrigin();
}

FQuat UBVHAnimation::GetGlobalJointRotation(int UJointID, int frame)
{
    return this->frames[frame].data[UJointID].ToQuat();
}

FMatrix UBVHAnimation::GetGlobalJointTransform(int UJointID, int frame)
{
    FMatrix nm = FMatrix::Identity * this->frames[frame].data[UJointID];
    return nm;
}

FVector UBVHAnimation::GetZeroJointPosition(int UJointID)
{
    return this->zeroPosture[UJointID].GetOrigin();
}

FMatrix UBVHAnimation::GetZeroJointTransform(FString& Name)
{
    int jointID = this->GetJointIDByName(Name);
    return this->GetZeroJointTransform(jointID);
}

FMatrix UBVHAnimation::GetZeroJointTransform(int JointID)
{
    return this->zeroPosture[JointID];
}

TArray<FVector> UBVHAnimation::GetZeroPositions()
{
    TArray<FVector> ZeroPositions;
    for (int i = 0; i < joints.Num(); i++) {
        ZeroPositions.Add(this->GetZeroJointPosition(i));
    }
    return ZeroPositions;
}

TArray<FMatrix> UBVHAnimation::GetZeroTransforms()
{
    TArray<FMatrix> ZeroTransforms;
    for (int i = 0; i < joints.Num(); i++) {
        ZeroTransforms.Add(this->GetZeroJointTransform(i));
    }
    return ZeroTransforms;
}

int UBVHAnimation::GetFrameNumberForTime(float time)
{
    int frameID = FMath::Clamp(time / this->FrameTime, 0, frames.Num() - 1);
    return frameID;
}

/// <summary>
/// This function can be called to change the current Frame position of a joint.
/// </summary>
/// <param name="id"></param>
/// <param name="position"></param>
void UBVHAnimation::SetJointPosition(int id, FVector position)
{
    this->SetJointPosition(id, this->Currentframe, position);
}

//Test with maybe Blueprint
void UBVHAnimation::SetJointPosition(int id, int frame, FVector position)
{
    FMatrix matrix = frames[frame].data[id];
    matrix.SetOrigin(position);
    frames[frame].data[id] = matrix;

}

/// <summary>
/// This function can be called to change the current Frame position of a joint.
/// </summary>
/// <param name="id"></param>
/// <param name="position"></param>
void UBVHAnimation::SetJointPositions(TArray<FVector> positions)
{
    this->SetJointPositions(this->Currentframe, positions);
}

void UBVHAnimation::SetJointPositions(int frame, TArray<FVector> positions)
{
    TArray<FMatrix> transforms = frames[frame].data;
    for (int i = 0; i < transforms.Num(); i++)
    {
        transforms[i].SetOrigin(positions[i]);
    }
}

TArray<FMatrix> UBVHAnimation::GetRootLocalTransform(int frame, int referenceframe = -1)
{
    if (referenceframe < 0)
        referenceframe = frame;
    TArray<FMatrix> jointTransforms = frames[frame].data;

    FMatrix invRoot = frames[referenceframe].data[0].Inverse();

    for (int i = 0; i < jointTransforms.Num(); i++) {
        jointTransforms[i] = jointTransforms[i] * invRoot;
    }

    return jointTransforms;
}

TArray<FVector> UBVHAnimation::GetRootLocalPositions(int frame, int referenceframe = -1)
{
    TArray<FMatrix> transforms = this->GetRootLocalTransform(frame, referenceframe);
    TArray<FVector> rootLocalPositions; 

    for (FMatrix t : transforms) {
        rootLocalPositions.Add(t.GetOrigin());
    }
    return rootLocalPositions;


}

TArray<FVector> UBVHAnimation::GetRootLocalVelocities(int frame, int referenceframe = -1, int pastframe = -1)
{
    if (referenceframe < 0)
        referenceframe = frame;
    if (pastframe < 0)
        pastframe = frame - 1; 

    TArray<FVector> jointVelocities; 
    if (frame >= 1) {
        FMatrix invRoot = frames[referenceframe].data[0].Inverse();
        TArray<FVector> jointFramePositions = this->GetGlobalJointPositions(frame);
        TArray<FVector> jointPastFramePositions = this->GetGlobalJointPositions(pastframe);
        for (int i = 0; i < jointFramePositions.Num(); i++) {
            FVector vel = jointFramePositions[i] - jointPastFramePositions[i];
            jointVelocities.Add(invRoot.TransformVector(vel));
        }

    }

    return jointVelocities ;
}

TArray<FVector> UBVHAnimation::GetRootLocalForward(int frame, int referenceframe = -1)
{
    TArray<FMatrix> transforms = this->GetRootLocalTransform(frame, referenceframe);

    TArray<FVector> localForwards; 
    for (FMatrix t : transforms) {
        FRotationMatrix rm = FRotationMatrix(t.Rotator());
        localForwards.Add(rm.GetUnitAxis(EAxis::X));
    }
    return localForwards;
}

TArray<FVector> UBVHAnimation::GetRootLocalUp(int frame, int referenceframe = -1)
{
    TArray<FMatrix> transforms = this->GetRootLocalTransform(frame, referenceframe);

    TArray<FVector> localUps;
    for (FMatrix t : transforms) {
        FRotationMatrix rm = FRotationMatrix(t.Rotator());
        localUps.Add(rm.GetUnitAxis(EAxis::Y));
    }
    return localUps;
}

TArray<FTransform> UBVHAnimation::GetLocalJointTransform(int frame)
{       
	TArray<FMatrix> localMatrices = this->Localframes[frame].data;
    TArray<FTransform> localTransforms;
    localTransforms.Reserve(localMatrices.Num());
    
    for (FMatrix m : localMatrices) {
        localTransforms.Add(FTransform(m));
    }

	return localTransforms;
}

FVector UBVHAnimation::GetCenterOfGravity(int frame)
{
    FVector cog = FVector::Zero();
    TArray<FVector> local = this->GetRootLocalPositions(frame);
    for (int i = 0; i < this->joints.Num(); i++) {
        cog += this->jointWeights[i] / 100.0 * local[i];
    }
    cog = this->frames[frame].data[0].TransformPosition(cog);
    return cog;
}

TArray<FTransform> UBVHAnimation::GetGlobalTransformsWithBaseRotationApplied(int frame)
{
    //Mirror Implementation from VisualizeFrame.

    TArray<FTransform> OutMatrices;

    // Safety check for valid frame
    if (frame < 0 || frame >= this->frames.Num())
    {
        UE_LOG(LogTemp, Warning, TEXT("GetGlobalBaseRotatedTransform: Invalid frame index."));
        return OutMatrices;
    }

    // Pre-allocate the array for performance
    OutMatrices.SetNumUninitialized(this->joints.Num());

    // -- Root & Height Offset Calculations (From your original code) --
    FVector origin = this->frames[frame].data[0].GetOrigin();
    FVector zeroOrigin = this->frames[0].data[0].GetOrigin();

    double deltaHeight = origin.Z - zeroOrigin.Z;
    // Note: FMath::Abs is preferred in UE C++ over abs()
    double heightcorrection = FMath::Abs(this->basePosition.Z / zeroOrigin.Z);

    // -- Optional: Actor Rotation --
    // FVector rHip = this->frames[frame].data[15].GetOrigin();
    // FVector lHip = this->frames[frame].data[19].GetOrigin();
    // FVector hDir = rHip - lHip;
    // FVector forward = hDir.Cross(FVector::UpVector);
    // FQuat ActorRotation = forward.Rotation().Quaternion();

    // Iterate through all joints
    for (int i = 0; i < this->joints.Num(); i++)
    {
        FString jointname = this->joints[i]->GetName();

        // 1. Calculate Final Rotation
        FQuat baseRotation = TryGetBaseRotation(jointname);
        FQuat animRotation = this->frames[frame].data[i].ToQuat();
        FQuat FinalRotation = animRotation * baseRotation;

        // 2. Calculate Final Position
        FVector jointpos = this->frames[frame].data[i].GetOrigin();
        FVector FinalPosition;

        if (i == 0)
        {
            // Root bone logic with your height correction (Your Block B)
            FinalPosition = FVector(
                jointpos.X + this->basePosition.X,
                jointpos.Y + this->basePosition.Y,
                deltaHeight + (this->basePosition.Z * heightcorrection)
            )/100;
        }
        else
        {
            // Standard bone logic
            FinalPosition = (jointpos + this->basePosition)/100;
        }

        // 3. Build the Transform and convert to Matrix
        FTransform BoneTransform(FinalRotation, FinalPosition, FVector::OneVector);
    }

    return OutMatrices;

}

/// <summary>
/// YEEEES, this works! for LiveLink Retargeting!
/// </summary>
void UBVHAnimation::CalculateLocalTransformsWithBaseRotationsApplied()
{
	this->Localframes.Empty();

    for (int frame = 0; frame < this->frames.Num(); frame++) {

		//For each frame we calculate the globalmatrices with the base rotation applied.
        TArray<FMatrix> globalMatrices;
        for (int i = 0; i < this->joints.Num(); i++) {
            FString jointname = this->joints[i]->GetName();
            FQuat baseRotation = TryGetBaseRotation(jointname);
            FQuat animRotation = this->frames[frame].data[i].ToQuat();
            FQuat FinalRotation = animRotation * baseRotation;
            FVector jointpos = this->frames[frame].data[i].GetOrigin();
            FMatrix finalMat = FinalRotation.ToMatrix();
            finalMat.SetOrigin(jointpos);
            globalMatrices.Add(finalMat);
        }
		//After that we calculate the local matrices from the global matrices and save them in the Localframes array.
		TArray<FMatrix> localMatrices;
		for (int i = 0; i < this->joints.Num(); i++) {
            int parentID = this->joints[i]->GetParentID();
            if (parentID >= 0) {
                FMatrix localMat = globalMatrices[i] * globalMatrices[parentID].Inverse();

                //REscale Translation by scale factor. 
				localMat.SetOrigin(localMat.GetOrigin() / 100);
                localMatrices.Add(localMat);
            }
            else {
				FMatrix localMat = globalMatrices[i];
				localMat.SetOrigin(localMat.GetOrigin() / 100);
                localMatrices.Add(localMat);
            }
        }
        FAnimFrame _frame = FAnimFrame();
        _frame.data = localMatrices;
        this->Localframes.Add(_frame);
	}
}

void UBVHAnimation::ClearAnimationData() {
    this->frames.Empty();
}
