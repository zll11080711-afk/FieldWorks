#include "FWTerminal.h"
#include "FWText.h"
#include "FWAssets.h"
#include "FWNetwork.h"
#include "FGCharacterPlayer.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionFactory.h"
#include "FGPipeSubsystem.h"
#include "FGPipeNetwork.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FGUseableInterface.h"
#include "Hologram/FGFactoryHologram.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/UnrealType.h"

namespace
{
template<class Prop,class Value>
void FWSet(UObject* Obj,const TCHAR* Name,Value V)
{
    if(Prop* P=FindFProperty<Prop>(Obj->GetClass(),Name)) P->SetPropertyValue_InContainer(Obj,V);
}
}
AFWTerminal::AFWTerminal()
{
    // The route picker needs remote receivers even outside their visual range.
    bAlwaysRelevant=true;
    if(!GetRootComponent()) SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Plant")));
    Chassis=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
    Chassis->SetupAttachment(GetRootComponent());
    Chassis->SetMobility(EComponentMobility::Static);
    Chassis->SetCollisionProfileName(TEXT("BlockAll"));
    Chassis->SetGenerateOverlapEvents(false);
    mHologramClass=AFGFactoryHologram::StaticClass();
    mFactoryTickFunction.bCanEverTick=true;
    FWSet<FBoolProperty>(this,TEXT("mIsUseable"),true);
    MaxRenderDistance=-1.f;
    Cable=CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("PowerConnection"));
    Cable->SetupAttachment(GetRootComponent());
    FWSet<FIntProperty>(Cable,TEXT("mMaxNumConnectionLinks"),1);
    PowerFoot=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PowerHousing"));
    PowerFoot->SetupAttachment(GetRootComponent());
    PowerFoot->SetMobility(EComponentMobility::Static);
    PowerFoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // Factory ports require a valid access index. The contents are the saved batch records.
    InterfaceBin=CreateDefaultSubobject<UFGInventoryComponent>(TEXT("ConveyorPort"));
    InterfaceBin->SetDefaultSize(1);
}
AFWSolidPacker::AFWSolidPacker(){Setup(EFWModel::SolidPacker);}
AFWFluidPacker::AFWFluidPacker(){Setup(EFWModel::FluidPacker);}
AFWLauncher::AFWLauncher(){Setup(EFWModel::Launcher);}
AFWSolidReceiver::AFWSolidReceiver(){Setup(EFWModel::SolidReceiver);}
AFWFluidReceiver::AFWFluidReceiver(){Setup(EFWModel::FluidReceiver);}
FString AFWTerminal::Code()const
{
    const TCHAR* Names[]={TEXT("PS"),TEXT("PF"),TEXT("FC"),TEXT("RS"),TEXT("RF")};
    return Names[int32(Type)];
}
FString AFWTerminal::Label()const
{
    if(!StationName.IsEmpty())return StationName;
    return FString::Printf(TEXT("%s #%02d"),*mDisplayName.ToString(),StationNumber);
}
int32 AFWTerminal::PowerMW()const
{
    if(Launcher() && bDeepSpace)return FWPlan::Disposal.Megawatts;
    const int32 Power[]={15,25,100,40,50};return Power[int32(Type)];
}
void AFWTerminal::ApplyPowerMode()
{
    // Same power field used by the base-game factory and by the building panel.
    FWSet<FFloatProperty>(this,TEXT("mPowerConsumption"),float(PowerMW()));
    RecalculateProducingPowerConsumption();
}
void AFWTerminal::Setup(EFWModel Kind)
{
    using namespace FieldWorks;
    Type=Kind;
    FWSet<FFloatProperty>(this,TEXT("mPowerConsumption"),float(PowerMW()));
    const FText Names[]={
        FieldWorks::Translate(TEXT("固体力场打包站"),TEXT("Solid Field Packer")),
        FieldWorks::Translate(TEXT("流体力场打包站"),TEXT("Fluid Field Packer")),
        FieldWorks::Translate(TEXT("双联货运电磁炮"),TEXT("Twin Cargo Launcher")),
        FieldWorks::Translate(TEXT("固体力场接收站"),TEXT("Solid Field Receiver")),
        FieldWorks::Translate(TEXT("流体力场接收站"),TEXT("Fluid Field Receiver"))};
    const FText Tips[]={
        FieldWorks::Translate(TEXT("自动将 50 件同种材料封装成一包。不同材料分开积累。"),TEXT("Seals 50 identical items into one cube. Mixed materials accumulate separately.")),
        FieldWorks::Translate(TEXT("每 25 m³ 同种液体或气体封成一包，通过传送带送出。"),TEXT("Seals 25 m³ of a liquid or gas. Cubes leave on a conveyor.")),
        FieldWorks::Translate(TEXT("接入封装包，按 E 选择接收站。两管交替发射，最快 2 秒一包。"),TEXT("Feed in cubes and press E to select receivers. Alternates barrels, up to one launch every 2 s.")),
        FieldWorks::Translate(TEXT("勾选需要的材料。可容纳 16 包，自动拆包，四个出口共用库存。"),TEXT("Choose materials to accept. Stores 16 batches and unpacks onto four belts.")),
        FieldWorks::Translate(TEXT("选择一种气体或液体。四个管口共用 400 m³ 缓冲罐。"),TEXT("Select one liquid or gas. Four pipe outlets share a 400 m³ tank."))};
    mDisplayName=Names[int32(Type)];mDescription=Tips[int32(Type)];
    mClearanceData.Reset();
    auto Space=[this](double X,double Y,double MinZ,double MaxZ,bool Top=false)
    {
        auto& B=mClearanceData.AddDefaulted_GetRef();
        const double H=(MaxZ-MinZ)*.5;
        B.ClearanceBox=FBox(FVector(-X,-Y,-H),FVector(X,Y,H));
        B.RelativeTransform=FTransform(FVector(0,0,MinZ+H));B.ExcludeForSnapping=Top;
    };
    FVector Power;
    if(Launcher()){Space(800,800,0,460);Space(1750,1750,460,2600,true);Power=FVector(181.1,-744.4,261.5);}
    else if(Packer()){Space(700,450,0,615);Power=FVector(-431,-155,528);}
    else {Space(1200,1200,0,485);Space(1225,1225,485,984,true);Power=FVector(-948,-804,325);}
    PowerFoot->SetRelativeLocationAndRotation(Power,FRotator(90,0,0));
    Cable->SetRelativeLocation(Power+FVector(0,0,88));
    auto Port=[this](bool Pipe,bool In,FVector P,double Yaw,int32 I)
    {
        const FRotator R(0,Yaw,0);
        const FString Name=FString::Printf(TEXT("%sConnection%d"),Pipe?TEXT("Pipe"):TEXT("Factory"),I);
        auto* Face=CreateDefaultSubobject<UStaticMeshComponent>(FName(*(Name+TEXT("_Housing"))));
        Face->SetupAttachment(GetRootComponent());
        Face->SetRelativeLocationAndRotation(P+R.RotateVector(Pipe?FVector(10,0,0):FVector(90,0,-100)),FRotator(0,Yaw-90.,0));
        Face->SetMobility(EComponentMobility::Static);
        Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Housings.Add(Face);
        if(Pipe)
        {
            auto* C=CreateDefaultSubobject<UFGPipeConnectionFactory>(FName(*Name));
            C->SetupAttachment(GetRootComponent());C->SetRelativeLocationAndRotation(P,R);
            C->SetPipeConnectionType(In?EPipeConnectionType::PCT_CONSUMER:EPipeConnectionType::PCT_PRODUCER);
            C->SetConnectorClearance(0.f);
            FWSet<FFloatProperty>(C,TEXT("mFluidBoxVolume"),5.f);
            FWSet<FBoolProperty>(C,TEXT("mApplyAdditionalPressure"),!In);
            Pipes.Add(C);
        }
        else
        {
            auto* C=CreateDefaultSubobject<UFGFactoryConnectionComponent>(FName(*Name));
            C->SetupAttachment(GetRootComponent());C->SetRelativeLocationAndRotation(P,R);
            C->SetDirection(In?EFactoryConnectionDirection::FCD_INPUT:EFactoryConnectionDirection::FCD_OUTPUT);
            C->SetConnectorClearance(100.f);C->SetForwardPeekAndGrabToBuildable(!In);
            if(In)Inlet=C;else Outlets.Add(C);
        }
    };
    if(Packer())
    {
        Port(Fluid(),true,Fluid()?FVector(-700,0,175):FVector(-600,0,100),180,0);
        Port(false,false,FVector(600,0,100),0,1);
    }
    else if(Launcher())Port(false,true,FVector(0,700,100),90,0);
    else for(int32 I=0;I<4;++I)
        Port(Fluid(),false,FVector(-600+400*I,Fluid()?1200:1100,Fluid()?175:100),90,I);
    MakeParts();
}
void AFWTerminal::PrepareModels()
{
    using namespace FieldWorks;
    LoadParts();
    if(!Chassis->GetStaticMesh()) Chassis->SetStaticMesh(BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),TEXT("SM_")+Code()+TEXT("_Body")));
    if(!PowerFoot->GetStaticMesh()) PowerFoot->SetStaticMesh(BuildAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/PowerPoleWall/Mesh/"),TEXT("SM_PowerPoleWall_MK1")));
    for(int32 I=0;I<Housings.Num();++I)
    {
        auto* Face=Housings[I].Get();
        const bool Pipe=Fluid() && (I==0 || Receiver());
        const FString Name=Pipe?TEXT("SM_Pipe_InPut_01"):((Launcher() || (Packer() && I==0))?TEXT("SM_Input_01"):TEXT("SM_Output_01"));
        if(!Face->GetStaticMesh()) Face->SetStaticMesh(BuildAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/FactoryInputs/Mesh/"),Name));
    }
}
void AFWTerminal::PreRegisterAllComponents()
{
    if(!IsTemplate() && Chassis && !IsRunningCommandlet())PrepareModels();
    Super::PreRegisterAllComponents();
}
void AFWTerminal::BeginPlay()
{
    if(Inlet){Inlet->SetInventory(InterfaceBin);Inlet->SetInventoryAccessIndex(0);}
    for(auto& Port:Outlets){Port->SetInventory(InterfaceBin);Port->SetInventoryAccessIndex(0);}
    for(auto& Port:Pipes) Port->SetInventoryAccessIndex(0);
    if(GetPowerInfo())Cable->SetPowerInfo(GetPowerInfo());
    Super::BeginPlay();
    if(Launcher() && bDeepSpace)
    {
        if(HasAuthority() && !bUniversalEjection)
        {
            bStop=true;bLegacyStopped=true;
            SwitchSpace(false);
        }
        else ApplyPowerMode();
    }
    if(GetPowerInfo() && Cable->GetPowerInfo()!=GetPowerInfo())Cable->SetPowerInfo(GetPowerInfo());
    if(!HasAuthority()){
        // Geometry and audio belong to the local world on both sides.
        // Factory_Tick, transfers and scheduling still require authority.
        bReady=true;
        if(auto* Net=GetWorld()->GetSubsystem<UFWNetwork>())Net->Join(this);
        return;
    }
    if(InterfaceBin->GetSizeLinear()<1)InterfaceBin->Resize(1);
    if(auto* Net=GetWorld()->GetSubsystem<UFWNetwork>())Net->Join(this);
    FScopeLock Guard(&Lock);bReady=true;
    PublishView(true);
}
void AFWTerminal::EndPlay(const EEndPlayReason::Type Reason)
{
    {FScopeLock Guard(&Lock);bReady=false;}
    StopAudio();
    ClosePanel();
    if(GetWorld())if(auto* Net=GetWorld()->GetSubsystem<UFWNetwork>())Net->Leave(this);
    Super::EndPlay(Reason);
}
bool AFWTerminal::CanProduce_Implementation()const{return true;}
bool AFWTerminal::Running()const{return !GetIsDismantled() && (HasAuthority()?(bReady && HasPower() && !IsProductionPaused()):View.bRunning);}
void AFWTerminal::Prime()
{
    if(Type!=EFWModel::FluidReceiver)return;
    FScopeLock Guard(&Lock);
    bPrime=false;
    if(!Liquid || !Litres)return;
    if(auto* Sub=AFGPipeSubsystem::Get(GetWorld()))
        for(auto& P:Pipes)if(P->IsConnected())
        {
            const int32 Id=P->GetPipeNetworkID();
            if(auto* Net=Sub->FindPipeNetwork(Id);Net && !Net->GetFluidDescriptor())Sub->TrySetNetworkFluidDescriptor(Id,Liquid);
        }
}
bool AFWTerminal::CanDismantle_Implementation()const
{
    if(Launcher() && Loads.ContainsByPredicate([](const FFWManifest& M){return M.bShot;}))return false;
    return Super::CanDismantle_Implementation();
}
void AFWTerminal::GetDismantleInventoryReturns(TArray<FInventoryStack>& Refund)const
{
    FScopeLock Guard(&Lock);Super::GetDismantleInventoryReturns(Refund);
    auto Return=[&](FWItem Item,int32 Amount)
    {
        if(!Item)return;
        const int32 Max=FMath::Max(1,UFGItemDescriptor::GetStackSize(Item));
        while(Amount>0){const int32 Q=FMath::Min(Amount,Max);Refund.Emplace(Q,Item);Amount-=Q;}
    };
    for(auto& Bin:Bins) Return(Bin.Kind,Bin.Units);
    for(auto K:Ready) Return(K,1);
    for(const auto& M:Loads)if(!M.bShot)
        if(const auto* P=UFWPackage::Lookup(M.Raw))Return(P->GetClass(),1);
    if(auto* P=UFWPackage::Lookup(Sealing))Return(P->GetClass(),1);
    if(auto* P=UFWPackage::Lookup(Liquid))Return(P->GetClass(),Litres/FWPlan::FluidBatch);
}
void AFWTerminal::UpdateUseState_Implementation(AFGCharacterPlayer*,const FVector&,UPrimitiveComponent*,FUseState& State)
{
    State.SetUseState(UFGUseState_Valid::StaticClass());
}
FText AFWTerminal::GetLookAtDecription_Implementation(AFGCharacterPlayer*,const FUseState&)const
{
    return StationName.IsEmpty()?mDisplayName:FText::FromString(StationName);
}
void AFWTerminal::OnUse_Implementation(AFGCharacterPlayer* Player,const FUseState&)
{
    if(Player && Player->IsLocallyControlled() && !GetIsDismantled())OpenPanel(Player);
}
