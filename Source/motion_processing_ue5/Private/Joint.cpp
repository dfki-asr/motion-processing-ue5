//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)


#include "Joint.h"

UJoint* UJoint::Make(int id, const FString& name, const FVector& offset, const TArray<FString>& channels, int parentID)
{
    UJoint* j = NewObject<UJoint>();
    j->ID = id;
    j->Name = name;
    j->Offset = offset;
    j->Channels = channels;
    j->ParentID = parentID;
    return j;
    // Constructor implementation...
}

void UJoint::SetParentID(int id) {
    ParentID = id;
}

void UJoint::AddChildID(int id) {
    UJoint::ChildrenIDs.Add(id);
}

int UJoint::GetID() const {
    return ID;
}

FString UJoint::GetName() const {
    return Name;
}

FVector UJoint::GetOffset() const {
    return Offset;
}

TArray<FString> UJoint::GetChannels() const {
    return Channels;
}

int UJoint::GetParentID() const {
    return ParentID;
}

TArray<int> UJoint::GetChildrenIDs() const {
    return ChildrenIDs;
}

UJoint::~UJoint() {
    // Cleanup operations, if needed
}
void UJoint::SetEndSite(FVector endSite) {
    this->EndSite = endSite;
}

void UJoint::SetNewScale(float scale) {
    this->Offset.Normalize();
    this->Offset = scale * this->Offset;
}

FVector UJoint::GetEndsite() {
    return this->EndSite;
}
