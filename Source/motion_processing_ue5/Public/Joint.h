//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)

#pragma once

#include <string>
#include <vector>
#include "Math/Matrix.h"// Assuming Matrix4x4 is already defined
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"

#include "Joint.generated.h"

UCLASS()
class MOTION_PROCESSING_UE5_API UJoint : public UObject{
public:
    GENERATED_BODY()

    static UJoint* Make(int id, const FString& name, const FVector& offset, const TArray<FString>& channels, int parentID);
    ~UJoint();
    // Getter functions
    int GetID() const;
    UFUNCTION(BlueprintCallable)
    FString GetName() const;
    FVector GetOffset() const;
    TArray<FString> GetChannels() const;
    int GetParentID() const;
    void SetParentID(int id) ;
    TArray<int> GetChildrenIDs() const;
    void AddChildID(int id) ;

    void SetEndSite(FVector endSite);
    FVector GetEndsite();

    void SetNewScale(float scale);

    // Setter functions if needed

    // Other member functions...

private:
    int ID;
    FString Name;
    FVector Offset;
    TArray<FString> Channels;
    int ParentID;
    TArray<int> ChildrenIDs;
    FVector EndSite;
    // Other private members...
};
