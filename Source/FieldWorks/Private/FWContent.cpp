#include "FWContent.h"
#include "FWTerminal.h"
#include "FWAssets.h"
#include "FWText.h"
#include "FWKinds.h"
#include "Registry/ModContentRegistry.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "FGCharacterPlayer.h"
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void UFWDescriptor::Setup(TSubclassOf<AFGBuildable> Result,TSubclassOf<UFGItemDescriptor> Template)
{
    mBuildableClass=Result;
    UpdateCachedStackSize();
    auto* Model=CastChecked<AFWTerminal>(Result->GetDefaultObject());
    mDisplayName=Model->mDisplayName;mDescription=Model->mDescription;
    mCategory=GetCategory(Template);mSubCategories.Reset();GetSubCategories(Template,mSubCategories);
    auto* Icon=FieldWorks::BuildAsset<UTexture2D>(TEXT("/FieldWorks/Models/"),TEXT("T_Icon")+Model->Code());
    SetSmallIcon(GetClass(),Icon?Icon:GetSmallIcon(Template));
    SetBigIcon(GetClass(),Icon?Icon:GetBigIcon(Template));
    Model->PrepareModels();
}
void UFWRecipe::Setup(TSubclassOf<UFGItemDescriptor> Result,TSubclassOf<UFGRecipe> Template,int32 Frames,int32 Motors,int32 Boards,int32 Plate)
{
    mDisplayNameOverride=true;
    mDisplayName=Result->GetDefaultObject<UFGItemDescriptor>()->mDisplayName;
    mProduct={FItemAmount(Result,1)};
    mIngredients={
        FItemAmount(GetDefault<UFWPack_Desc_ModularFrameHeavy>()->Material,Frames),
        FItemAmount(GetDefault<UFWPack_Desc_Motor>()->Material,Motors),
        FItemAmount(GetDefault<UFWPack_Desc_CircuitBoard>()->Material,Boards),
        FItemAmount(GetDefault<UFWPack_Desc_AluminumPlate>()->Material,Plate)};
    mProducedIn.Reset();
    for(const auto& Class:UFGRecipe::GetProducedIn(Template))if(Class)mProducedIn.Add(TSoftClassPtr<UObject>(Class.Get()));
    mManufactoringDuration=1.f;
}
UFWUnlock::UFWUnlock()
{
    mRecipes={UFWRecipeSolidPacker::StaticClass(),
              UFWRecipeFluidPacker::StaticClass(),
              UFWRecipeLauncher::StaticClass(),
              UFWRecipeSolidReceiver::StaticClass(),
              UFWRecipeFluidReceiver::StaticClass()};
}
UFWSchematic::UFWSchematic()
{
    mType=ESchematicType::EST_Custom;
    mDisplayName=FieldWorks::Translate(TEXT("货物电磁弹射系统"),TEXT("Electromagnetic Cargo Launch System"));
    mTechTier=7;
    mTimeToComplete=0.f;
    mUnlocks.Add(CreateDefaultSubobject<UFWUnlock>(TEXT("FieldWorksSchematics")));
    mUnlocks.Add(CreateDefaultSubobject<UFWUnlockCubes>(TEXT("FieldWorksBeltItems")));
}
UFWWorldModule::UFWWorldModule()
{
    bRootModule=true;mSchematics.Add(UFWSchematic::StaticClass());
}
namespace
{
UClass* FWAnchor()
{
    return LoadClass<UFGRecipe>(nullptr,TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_DroneStation.Recipe_DroneStation_C"));
}
void FWRegister()
{
    UFWPackage::Prepare();
    // Register the sealed variants as inventory items before the conveyor renderer
    // collects descriptors. They have no crafting-bench or hand-unpack recipes.
    for(auto* Unlock:UFGSchematic::GetUnlocks(UFWSchematic::StaticClass()))
        if(auto* Items=Cast<UFWUnlockCubes>(Unlock))
        {
            Items->mItemDescriptors.Reset();
            for(auto* D:UFWPackage::All())Items->mItemDescriptors.Add(D->GetClass());
        }
    auto* Recipe=FWAnchor();
    auto* Template=LoadClass<UFGItemDescriptor>(nullptr,TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/Desc_DroneStation.Desc_DroneStation_C"));
    if(!Template || !Recipe){UE_LOG(LogTemp,Error,TEXT("[FieldWorks] Missing drone port references"));return;}
    FieldWorks::KeepDescriptorAsset(Template);
    FieldWorks::KeepDescriptorAsset(Recipe);
    GetMutableDefault<UFWDescSolidPacker>()->Setup(AFWSolidPacker::StaticClass(),Template);
    GetMutableDefault<UFWRecipeSolidPacker>()->Setup(UFWDescSolidPacker::StaticClass(),Recipe,2,4,6,20);
    GetMutableDefault<UFWDescFluidPacker>()->Setup(AFWFluidPacker::StaticClass(),Template);
    GetMutableDefault<UFWRecipeFluidPacker>()->Setup(UFWDescFluidPacker::StaticClass(),Recipe,2,6,8,24);
    GetMutableDefault<UFWDescLauncher>()->Setup(AFWLauncher::StaticClass(),Template);
    GetMutableDefault<UFWRecipeLauncher>()->Setup(UFWDescLauncher::StaticClass(),Recipe,6,12,12,40);
    GetMutableDefault<UFWDescSolidReceiver>()->Setup(AFWSolidReceiver::StaticClass(),Template);
    GetMutableDefault<UFWRecipeSolidReceiver>()->Setup(UFWDescSolidReceiver::StaticClass(),Recipe,4,6,8,24);
    GetMutableDefault<UFWDescFluidReceiver>()->Setup(AFWFluidReceiver::StaticClass(),Template);
    GetMutableDefault<UFWRecipeFluidReceiver>()->Setup(UFWDescFluidReceiver::StaticClass(),Recipe,4,8,8,28);
    UE_LOG(LogTemp,Display,TEXT("[FieldWorks] Five stations configured"));
}
void FWUnlockWhenReady(UWorld* W)
{
    if(!W || W->GetNetMode()==NM_Client)return;
    UClass* Anchor=FWAnchor();if(!Anchor)return;
    TWeakObjectPtr<UWorld> Weak(W);
    TSharedRef<FTimerHandle> Timer=MakeShared<FTimerHandle>();
    W->GetTimerManager().SetTimer(*Timer,FTimerDelegate::CreateLambda([Weak,Anchor,Timer]()
    {
        auto* World=Weak.Get();if(!World || !World->HasBegunPlay())return;
        auto* Recipes=AFGRecipeManager::Get(World);auto* Schemes=AFGSchematicManager::Get(World);
        if(!Recipes || !Schemes || !Recipes->IsRecipeAvailable(Anchor))return;
        if(!Schemes->IsSchematicPurchased(UFWSchematic::StaticClass()))
        {
            auto* Player=Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerCharacter(World,0));
            if(!Player)return;
            Schemes->GiveAccessToSchematic(UFWSchematic::StaticClass(),Player);
        }
        if(!Recipes->IsRecipeAvailable(UFWRecipeLauncher::StaticClass()))Recipes->AddAvailableRecipes(GetDefault<UFWUnlock>()->GetRecipesToUnlock());
        World->GetTimerManager().ClearTimer(*Timer);
        UE_LOG(LogTemp,Display,TEXT("[FieldWorks] Recipes unlocked"));
    }),2.f,true,1.f);
}
}
void UFWWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if(Phase==ELifecyclePhase::CONSTRUCTION)FWRegister();
    Super::DispatchLifecycleEvent(Phase);
    if(Phase==ELifecyclePhase::INITIALIZATION)
    {
        if(auto* Registry=UModContentRegistry::Get(GetWorld()))
            for(auto* D:UFWPackage::All())Registry->GetItemDescriptorInfo(D->GetClass());
        FWUnlockWhenReady(GetWorld());
    }
}
