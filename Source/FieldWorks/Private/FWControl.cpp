#include "FWControl.h"
#include "FWTerminal.h"
#include "FGPlayerController.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "Net/UnrealNetwork.h"

UFWInstance::UFWInstance()
{
    bRootModule=true;
    RemoteCallObjects.Add(UFWControl::StaticClass());
}
void UFWControl::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UFWControl,bReady);
}
bool UFWControl::AcceptRequest(AFWTerminal* Terminal)
{
    auto* PC=GetOwnerPlayerController();
    auto* P=GetOwnerPlayerCharacter();
    if(!IsValid(PC)||!IsValid(P)||PC->GetPawn()!=P||!IsValid(Terminal)||PC->GetWorld()!=Terminal->GetWorld())return false;
    const double Now=FPlatformTime::Seconds();
    Credit=FMath::Min(32.,Credit+FMath::Max(0.,Now-LastRequest)*20.);
    LastRequest=Now;
    if(Credit<1.)return false;
    Credit-=1.;
    return true;
}
void UFWControl::ServerOrder_Implementation(AFWTerminal* Terminal,EFWOrder Action,int32 Value,
    TSubclassOf<UFGItemDescriptor> Item,AFWTerminal* Destination,const FString& Name)
{
    if(!AcceptRequest(Terminal))return;
    auto* P=GetOwnerPlayerCharacter();
    const bool Ok=Terminal->ExecuteOrder(P,Action,Value,Item,Destination,Name);
    ClientResult(Terminal,Action,Ok);
}
void UFWControl::ServerDispatch_Implementation(AFWTerminal* Desk,AFWTerminal* Subject,EFWOrder Action,int32 Value,
    TSubclassOf<UFGItemDescriptor> Item,AFWTerminal* Destination,const FString& Name)
{
    if(!AcceptRequest(Desk))return;
    const bool Ok=IsValid(Subject)&&Subject->ExecuteOrder(GetOwnerPlayerCharacter(),Action,Value,Item,Destination,Name,Desk);
    ClientDispatch(Desk,IsValid(Subject)?Subject:nullptr,Action,Ok);
}
void UFWControl::ClientDispatch_Implementation(AFWTerminal* Desk,AFWTerminal* Subject,EFWOrder Action,bool bSuccess)
{
    if(IsValid(Desk)&&!Desk->HasAuthority())Desk->ReportDispatch(Subject,Action,bSuccess);
}
bool AFWTerminal::SendDispatch(AFGCharacterPlayer* P,AFWTerminal* Subject,EFWOrder Action,int32 Value,FWItem Item,AFWTerminal* Destination,const FString& Name)
{
    if(!IsValid(P)||!P->IsLocallyControlled()||!Panel||!IsValid(Subject)||GetIsDismantled())return false;
    if(HasAuthority()){
        const bool Ok=Subject->ExecuteOrder(P,Action,Value,Item,Destination,Name,this);
        ReportDispatch(Subject,Action,Ok);
        return Ok;
    }
    auto* PC=Cast<AFGPlayerController>(P->GetController());
    auto* Remote=PC?PC->GetRemoteCallObjectOfClass<UFWControl>():nullptr;
    if(!Remote){ReportDispatch(Subject,Action,false);return false;}
    Remote->ServerDispatch(this,Subject,Action,Value,Item,Destination,Name.Left(42));
    return true;
}
void UFWControl::ClientResult_Implementation(AFWTerminal* Terminal,EFWOrder Action,bool bSuccess)
{
    if(IsValid(Terminal)&&!Terminal->HasAuthority())Terminal->ReportOrder(Action,bSuccess);
}

bool AFWTerminal::Request(AFGCharacterPlayer* P,EFWOrder Action,int32 Value,FWItem Item,AFWTerminal* Destination,const FString& Name)
{
    if(!IsValid(P)||!P->IsLocallyControlled()||!Panel||GetIsDismantled())return false;
    if(HasAuthority()){
        const bool Ok=ExecuteOrder(P,Action,Value,Item,Destination,Name);
        ReportOrder(Action,Ok);
        return Ok;
    }
    auto* PC=Cast<AFGPlayerController>(P->GetController());
    auto* Remote=PC?PC->GetRemoteCallObjectOfClass<UFWControl>():nullptr;
    if(!Remote){ReportOrder(Action,false);return false;}
    Remote->ServerOrder(this,Action,Value,Item,Destination,Name.Left(42));
    return true;
}
bool AFWTerminal::ExecuteOrder(AFGCharacterPlayer* P,EFWOrder Action,int32 Value,FWItem Item,AFWTerminal* Destination,const FString& Name,AFWTerminal* Desk)
{
    const auto* LocalTerminal=Desk?Desk:this;
    if(!HasAuthority()||!IsInGameThread()||!bReady||GetIsDismantled()||IsActorBeingDestroyed()||
       !IsValid(LocalTerminal)||!LocalTerminal->HasAuthority()||LocalTerminal->GetWorld()!=GetWorld()||!LocalTerminal->bReady||
       LocalTerminal->IsActorBeingDestroyed()||LocalTerminal->GetIsDismantled()||
       !IsValid(P)||P->GetWorld()!=GetWorld()||P->IsDrivingVehicle()||
       !P->GetHealthComponent()||P->GetHealthComponent()->IsDead()||
       FVector::DistSquared(P->GetActorLocation(),LocalTerminal->GetActorLocation())>FMath::Square(3800.))return false;
    FScopeLock Guard(&Lock);
    if(Desk){
        // Never turn a map selection into a transfer, a tank purge or a disposal command.
        // A paused ejection launcher must be resumed physically at the launcher.
        if((!Launcher()&&!Receiver())||(bDeepSpace&&Action!=EFWOrder::Rename&&!(Action==EFWOrder::Pause&&Value==1)))return false;
        switch(Action){
        case EFWOrder::Rename: case EFWOrder::Pause: case EFWOrder::Policy:
        case EFWOrder::Channel: case EFWOrder::Pair: case EFWOrder::Route:
        case EFWOrder::Filter: case EFWOrder::Demand: break;
        default:return false;
        }
    }
    const bool Yes=Value==1;
    const bool Flag=Yes||Value==0;
    switch(Action){
    case EFWOrder::Rename:{
        if(Name.Len()>42)return false;
        FString Clean=Name.TrimStartAndEnd();
        for(TCHAR C:Clean)if(C<32||C==127)return false;
        StationName=MoveTemp(Clean);
        break;
    }
    case EFWOrder::Pause:
        if(!Flag)return false;
        bStop=Yes;bLegacyStopped=false;break;
    case EFWOrder::Space:
        if(!Flag||!Launcher()||!SwitchSpace(Yes))return false;
        break;
    case EFWOrder::Policy:
        if(!Flag||Packer())return false;
        SetNetwork(Yes,Channel);break;
    case EFWOrder::Channel:
        if(Packer()||Value<0||Value>9999)return false;
        SetNetwork(bNetworked,Value);break;
    case EFWOrder::Pair:
        if(!Launcher()||!Flag)return false;
        if(bPairs!=Yes)ChangePairMode();
        break;
    case EFWOrder::Route:
        if(!Launcher()||!Flag||!IsValid(Destination)||Destination==this||!Destination->Receiver()||
            !Destination->bReady||Destination->GetIsDismantled()||Destination->IsActorBeingDestroyed()||
            Destination->GetWorld()!=GetWorld()||!Destination->HasAuthority())return false;
        if(Yes)Stations.AddUnique(Destination);
        else if(Stations.RemoveSingle(Destination))
            for(auto& Cursor:Cursors)if(Cursor.Previous==Destination)Cursor.bPartner=false;
        break;
    case EFWOrder::Filter:
        if(!Receiver()||!Flag||!UFWPackage::Lookup(Item))return false;
        if(Filters.Contains(Item)!=Yes&&!SwitchFilter(Item))return false;
        break;
    case EFWOrder::Demand:
        if(!Receiver()||!Filters.Contains(Item)||!UFWPackage::Lookup(Item)||(Value!=1&&Value!=-1))return false;
        SetTarget(Item,TargetCubes(Item)+Value);break;
    case EFWOrder::Load:
        if(!Item||!UFWPackage::FromPack(Item)||!LoadFromPlayer(P->GetInventory(),Item))return false;
        break;
    case EFWOrder::TakeCube:
    case EFWOrder::TakeStock:{
        const bool Packed=Action==EFWOrder::TakeCube;
        if(!Item||Value<INDEX_NONE||!(Packed?UFWPackage::FromPack(Item):UFWPackage::Lookup(Item)))return false;
        if(!MoveToPlayer(P->GetInventory(),Item,Packed,Value))return false;
        break;
    }
    case EFWOrder::Drain:
        // The second click must still refer to the same remainder. Never
        // empty a newly received batch or a different fluid across latency.
        if(!Item||Liquid!=Item||Value<Litres||Value>=FWPlan::FluidBatch||!DrainRemainder())return false;
        break;
    default:return false;
    }
    if(!P->IsLocallyControlled()&&Panel&&(Action==EFWOrder::Rename||Action==EFWOrder::Pause||
        Action==EFWOrder::Space||Action==EFWOrder::Policy||Action==EFWOrder::Channel||Action==EFWOrder::Pair))
        DirtyPanel();
    PublishView(true);
    return true;
}
