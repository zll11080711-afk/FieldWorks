#include "FWTerminal.h"
#include "FWNetwork.h"
#include "Engine/World.h"

// Only the game thread creates and commits manifests. We rebuild this short
// channel index on topology changes, never once per projectile or simulation step.
const TArray<TWeakObjectPtr<AFWTerminal>>* UFWNetwork::ChannelPorts(int32 Id)
{
    if(bReindex)
    {
        Channels.Reset();
        for(auto Weak:Members)
            if(auto* T=Weak.Get();T && T->Receiver() && T->bNetworked && !T->GetIsDismantled())
                Channels.FindOrAdd(T->Channel).Add(Weak);
        bReindex=false;
    }
    return Channels.Find(Id);
}
void AFWTerminal::SetNetwork(bool Active,int32 Id)
{
    if(!IsInGameThread() || !HasAuthority() || Packer())return;
    FScopeLock Guard(&Lock);
    const int32 Safe=FMath::Clamp(Id,0,9999);
    if(Active==bNetworked && Channel==Safe)return;
    bNetworked=Active;Channel=Safe;ReviewAfter=0.;
    if(Receiver())
        if(auto* N=GetWorld()->GetSubsystem<UFWNetwork>())N->MarkRoutesDirty();
}
int32 AFWTerminal::StockOf(FWItem Raw)const
{
    FScopeLock Guard(&Lock);
    if(Fluid())return Liquid==Raw?Litres:0;
    int32 Items=0;
    for(const auto& Row:Bins)if(Row.Kind==Raw)Items+=Row.Units;
    return Items;
}
int32 AFWTerminal::TargetCubes(FWItem Raw)const
{
    const auto* Row=Demands.FindByPredicate([&](const FFWDemand& D){return D.Kind==Raw;});
    return Row?FMath::Clamp(Row->Cubes,1,FWPlan::Slots):4;
}
void AFWTerminal::SetTarget(FWItem Raw,int32 Packages)
{
    if(!IsInGameThread() || !HasAuthority() || !Receiver())return;
    FScopeLock Guard(&Lock);
    if(!Filters.Contains(Raw))return;
    auto* Row=Demands.FindByPredicate([&](const FFWDemand& D){return D.Kind==Raw;});
    if(!Row){Row=&Demands.AddDefaulted_GetRef();Row->Kind=Raw;}
    Row->Cubes=FMath::Clamp(Packages,1,FWPlan::Slots);
}
int32 AFWTerminal::DemandGap(FWItem Raw)const
{
    FScopeLock Guard(&Lock);
    if(!bNetworked || !Filters.Contains(Raw))return 0;
    return FWPlan::MissingCubes(TargetCubes(Raw),StockOf(Raw),Booked.FindRef(Raw),
            Fluid()?FWPlan::FluidBatch:FWPlan::SolidBatch);
}
void AFWTerminal::Book(FWItem Raw,int32 Slot,bool bFlying)
{
    FScopeLock Guard(&Lock);
    if(Slot>=0 && Slot<FWPlan::Slots)
    {
        ReservedMask|=1u<<Slot;
        if(bFlying)AirborneMask|=1u<<Slot;
        IncomingAt[Slot]=Raw;
    }
    ++Incoming;
    ++Booked.FindOrAdd(Raw);
    if(Fluid())IncomingType=Raw;
}
void AFWTerminal::Release(FWItem Raw,int32 Slot)
{
    FScopeLock Guard(&Lock);
    if(Slot<0 || Slot>=FWPlan::Slots || !(ReservedMask&(1u<<Slot)))return;
    ReservedMask&=~(1u<<Slot);AirborneMask&=~(1u<<Slot);IncomingAt[Slot]=nullptr;
    if(auto* Count=Booked.Find(Raw);Count && --*Count<=0)Booked.Remove(Raw);
    if(--Incoming<=0){Incoming=0;IncomingType=nullptr;}
}
int32 AFWTerminal::CommitTo(AFWTerminal* Port,FWItem Shell,int32 Count)
{
    // Reserve before removing each cube. Other cannons see this updated demand
    // even within the same 1/60-second simulation step.
    auto* Package=UFWPackage::FromPack(Shell);
    if(!Package || !IsValid(Port) || Port->GetIsDismantled())return 0;
    int32 Loaded=0;
    for(;Loaded<Count;++Loaded)
    {
        const int32 Index=Ready.IndexOfByKey(Shell);
        if(Index==INDEX_NONE)break;
        int32 Slot=Port->Reserve(Package->Material);if(Slot<0)break;
        FFWManifest& M=Loads.AddDefaulted_GetRef();
        M.Port=Port;M.Raw=Package->Material;M.Age=-FWPlan::LoadTime-Loaded*FWPlan::Interval;
        M.Slot=Slot;M.bLeft=bNextLeft;bNextLeft=!bNextLeft;
        Ready.RemoveAt(Index);
    }
    if(Loaded)NextFeed=Loaded*FWPlan::Interval;
    return Loaded;
}
bool AFWTerminal::AutoSchedule()
{
    if(ReviewAfter>1.e-6)return false;
    // Avoid rescanning a blocked queue 60 times per second. This timer is
    // independent of the lift pitch and never moves a physical shelf.
    ReviewAfter=.25;
    auto* N=GetWorld()->GetSubsystem<UFWNetwork>();if(!N)return false;
    const auto* Ports=N->ChannelPorts(Channel);if(!Ports)return false;
    AFWTerminal* Winner=nullptr;
    FWItem Cargo;
    FWPlan::Need Best;
    TArray<FWItem,TInlineAllocator<FWPlan::ShellLimit>> Seen;
    for(auto Shell:Ready)
    {
        if(Seen.Contains(Shell))continue;
        Seen.Add(Shell);
        const auto* Def=UFWPackage::FromPack(Shell);if(!Def)continue;
        for(const auto& Ref:*Ports)
        {
            auto* To=Ref.Get();
            if(!To || To->GetIsDismantled() || !To->bNetworked || To->Channel!=Channel || To->Fluid()!=Def->bPipe)continue;
            const FWItem Raw=Def->Material;
            FScopeLock Read(&To->Lock);
            if(!To->Capacity(Raw))continue;
            FWPlan::Need Need{To->DemandGap(Raw),To->TargetCubes(Raw),
                FVector::DistSquared(GetActorLocation(),To->GetActorLocation())};
            if(Need.Missing && (!Winner || FWPlan::MoreUrgent(Need,Best)))
            { Winner=To;Cargo=Shell;Best=Need; }
        }
    }
    // One decision per cube prevents an implicit second commitment. The
    // manual route cursor and paired option are retained but never advanced.
    if(!Winner || !CommitTo(Winner,Cargo,1))return false;
    ReviewAfter=0.;
    return true;
}
void AFWTerminal::Meter(bool bPipe,bool bEjected)
{
    // Rates are a trailing simulated minute, not steady-state estimates.
    // Only lifetime ejection counters are serialized.
    Minute.RemoveAll([&](const FFWRateSample& E){return RateClock-E.Time>=60.;});
    Minute.Add(FFWRateSample{RateClock,bPipe,bEjected});
}
int32 AFWTerminal::MinuteCubes(bool bPipe,bool bEjected)const
{
    FScopeLock Guard(&Lock);
    if(!HasAuthority())return View.Rate[(bPipe?1:0)+(bEjected?2:0)];
    int32 Count=0;
    for(const auto& E:Minute)if(E.bFluid==bPipe && E.bEjected==bEjected && RateClock-E.Time<60.)++Count;
    return Count;
}
