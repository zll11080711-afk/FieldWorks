#include "FWPackage.h"
#include "FWKinds.h"
#include "FWText.h"
#include "FWAssets.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"

namespace
{
    // Only read on factory worker threads. Published once before BeginPlay, never mutated later.
    TMap<UClass*,UFWPackage*> ByMaterial;
    TMap<UClass*,UFWPackage*> ByPackage;
    TArray<UFWPackage*> Catalogue;
}
UFWPackage::UFWPackage()
{
    mForm=EResourceForm::RF_SOLID;
    mStackSize=EStackSize::SS_ONE;
    mEnergyValue=0;
    mCanBeDiscarded=false; // Unknown/unbound classes remain protected until Prepare resolves their contents.
}
UFWPackage* UFWPackage::Lookup(FWItem Type){ return ByMaterial.FindRef(Type.Get()); }
UFWPackage* UFWPackage::FromPack(FWItem Type){ return ByPackage.FindRef(Type.Get()); }
const TArray<UFWPackage*>& UFWPackage::All(){return Catalogue;}
void UFWPackage::Prepare()
{
    check(IsInGameThread());
    if(!Catalogue.IsEmpty())return;
    using namespace FieldWorks;
    UStaticMesh* Mesh=BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),TEXT("SM_Packet"));
    auto Bind=[Mesh](UClass* Packet,const TCHAR* Path)
    {
        UClass* Source=LoadClass<UFGItemDescriptor>(nullptr,Path);
        if(!Source){UE_LOG(LogTemp,Warning,TEXT("[FieldWorks] Unavailable material %s"),Path);return;}
        UFWPackage* D=Packet->GetDefaultObject<UFWPackage>();
        const auto Form=GetForm(Source);
        D->bPipe=Form==EResourceForm::RF_LIQUID || Form==EResourceForm::RF_GAS;
        if(!D->bPipe && Form!=EResourceForm::RF_SOLID)return;
        KeepDescriptorAsset(Source);
        // Native descriptors are created without a cooked Blueprint's PostLoad.
        D->UpdateCachedStackSize();
        D->Material=Source;
        // A cube is a single stack in the normal inventory. Respect the material's
        // disposal policy, including protected waste. This also covers pre-existing cubes.
        D->mCanBeDiscarded=UFGItemDescriptor::CanBeDiscarded(Source);
        D->mConveyorMesh=Mesh;
        D->mRadioactiveDecay=GetRadioactiveDecay(Source)*float(D->bPipe?25:50);
        D->mSmallIcon=GetSmallIcon(Source);
        D->mPersistentBigIcon=GetBigIcon(Source);
        KeepDescriptorAsset(D->mSmallIcon.Get());
        KeepDescriptorAsset(D->mPersistentBigIcon.Get());
        const FString Units=D->bPipe?TEXT("25 m³"):TEXT("×50");
        D->mDisplayName=FText::FromString(FieldWorks::Language(TEXT("力场包 · "),TEXT("Field cube · "))+GetItemName(Source).ToString()+TEXT("  ")+Units);
        D->mDescription=D->mCanBeDiscarded?
            FieldWorks::Translate(TEXT("用传送带送入货运电磁炮，接收站会自动解包。丢进背包垃圾桶会销毁整包货物。"),TEXT("Belt this cube into a launcher. The receiver unpacks it. Moving it to the inventory trash destroys the entire cargo.")):
            FieldWorks::Translate(TEXT("内含不可丢弃的物料。送往接收站解包，或在炮台切换至抛射模式永久销毁。"),TEXT("Protected cargo cannot go in the trash. Deliver it to a receiver or eject it permanently at a launcher."));
        ByPackage.Add(Packet,D);
        ByMaterial.Add(Source,D);
        Catalogue.Add(D);
    };
    #include "FWCatalog.inl"
    Catalogue.Sort([](const UFWPackage& A,const UFWPackage& B){return GetItemName(A.Material).CompareTo(GetItemName(B.Material))<0;});
    UE_LOG(LogTemp,Display,TEXT("[FieldWorks] Registered %d material identities, packet mesh %s"),Catalogue.Num(),*GetNameSafe(Mesh));
}
