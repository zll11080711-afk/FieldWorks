#pragma once
#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Unlocks/FGUnlockItemDescriptor.h"
#include "FWContent.generated.h"

UCLASS(Abstract)
class FIELDWORKS_API UFWDescriptor : public UFGBuildingDescriptor
{
    GENERATED_BODY()
public:
    void Setup(TSubclassOf<AFGBuildable> Result,TSubclassOf<UFGItemDescriptor> Template);
};
UCLASS(Abstract)
class FIELDWORKS_API UFWRecipe : public UFGRecipe
{
    GENERATED_BODY()
public:
    void Setup(TSubclassOf<UFGItemDescriptor> Result,TSubclassOf<UFGRecipe> Template,int32 Frames,int32 Motors,int32 Boards,int32 Plate);
};
UCLASS()
class FIELDWORKS_API UFWDescSolidPacker : public UFWDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWRecipeSolidPacker : public UFWRecipe
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWDescFluidPacker : public UFWDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWRecipeFluidPacker : public UFWRecipe
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWDescLauncher : public UFWDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWRecipeLauncher : public UFWRecipe
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWDescSolidReceiver : public UFWDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWRecipeSolidReceiver : public UFWRecipe
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWDescFluidReceiver : public UFWDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWRecipeFluidReceiver : public UFWRecipe
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWUnlock : public UFGUnlockRecipe
{
    GENERATED_BODY()
public:
    UFWUnlock();
};
UCLASS()
class FIELDWORKS_API UFWUnlockCubes : public UFGUnlockItemDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class FIELDWORKS_API UFWSchematic : public UFGSchematic
{
    GENERATED_BODY()
public:
    UFWSchematic();
};
UCLASS()
class FIELDWORKS_API UFWWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
public:
    UFWWorldModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
