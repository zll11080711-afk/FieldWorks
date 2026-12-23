#pragma once
#include "CoreMinimal.h"
#include "Resources/FGItemDescriptor.h"
#include "FWPackage.generated.h"

using FWItem = TSubclassOf<UFGItemDescriptor>;
UCLASS(Abstract)
class FIELDWORKS_API UFWPackage : public UFGItemDescriptor
{
    GENERATED_BODY()
public:
    UFWPackage();
    UPROPERTY() TSubclassOf<UFGItemDescriptor> Material;
    UPROPERTY() bool bPipe = false;
    static void Prepare();
    static UFWPackage* Lookup(FWItem MaterialClass);
    static UFWPackage* FromPack(FWItem PackageClass);
    static const TArray<UFWPackage*>& All();
    int32 Batch() const { return bPipe ? 25000 : 50; }
};
