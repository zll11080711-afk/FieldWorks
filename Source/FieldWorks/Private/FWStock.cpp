#include "FWTerminal.h"
#include "FWNetwork.h"
#include "Engine/World.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionFactory.h"

bool AFWTerminal::MoveToPlayer(UFGInventoryComponent* Bag,FWItem Kind,bool Package,int32 Slot)
{
    if(!Bag || !Kind || !HasAuthority() || !IsInGameThread())return false;
    FScopeLock Guard(&Lock);
    if(Package)
    {
        const int32 Index=Slot==INDEX_NONE?Ready.IndexOfByKey(Kind):Slot;
        if(!Ready.IsValidIndex(Index) || Ready[Index]!=Kind || !UFWPackage::FromPack(Kind))return false;
        const FInventoryStack Packet(1,Kind);
        if(!Bag->HasEnoughSpaceForStack(Packet) || Bag->AddStack(Packet,false)!=1)return false;
        Ready.RemoveAt(Index);
        return true;
    }
    if(Fluid() || Launcher())return false;
    const int32 Index=Bins.IndexOfByPredicate([Kind,Slot](const FFWBatch& B){return B.Kind==Kind && B.Units>0 && (Slot==INDEX_NONE || Slot==B.Slot);});
    if(Index<0)return false;
    const int32 Count=FMath::Min(Bins[Index].Units,FMath::Max(1,UFGItemDescriptor::GetStackSize(Kind)));
    const int32 Accepted=Bag->AddStack(FInventoryStack(Count,Kind),true);
    if(Accepted<=0)return false;
    Bins[Index].Units-=Accepted;
    if(!Bins[Index].Units)Bins.RemoveAt(Index);
    return true;
}
// Caller holds Lock. The operator may cancel up to the trigger; reserve the
// original slots until then, even with a fast belt feeding a full launcher.
bool AFWTerminal::CanQueueCube()const
{
    int32 Occupied=Ready.Num();
    if(bDeepSpace)
        for(const auto& M:Loads)if(M.Disposing() && !M.bShot)++Occupied;
    return Occupied<FWPlan::ShellLimit;
}
bool AFWTerminal::LoadFromPlayer(UFGInventoryComponent* Bag,FWItem Exact)
{
    if(!Bag || !Launcher() || !HasAuthority() || !IsInGameThread())return false;
    FScopeLock Guard(&Lock);
    if(!CanQueueCube())return false;
    for(int32 I=0;I<Bag->GetSizeLinear();++I)
    {
        FInventoryStack Stack;
        if(!Bag->GetStackFromIndex(I,Stack) || !Stack.HasItems())continue;
        const FWItem Kind=Stack.Item.GetItemClass();
        if(!UFWPackage::FromPack(Kind) || Stack.Item.HasState() || (Exact && Exact!=Kind))continue;
        const int32 Before=Bag->GetNumItems(Kind);
        Bag->RemoveFromIndex(I,1);
        if(Bag->GetNumItems(Kind)!=Before-1)return false;
        Ready.Add(Kind);
        return true;
    }
    return false;
}
bool AFWTerminal::DrainRemainder()
{
    // Explicit, local purge only. Never touches connected pipes, whole packages or flights.
    FScopeLock Guard(&Lock);
    if(!HasAuthority() || !bStop || !Fluid() || Incoming || Sealing || !Litres || Litres>=FWPlan::FluidBatch)return false;
    Litres=0;Liquid=nullptr;FluidCells.Reset();bPrime=false;
    return true;
}
int32 AFWTerminal::StockCount()const
{
    FScopeLock Guard(&Lock);
    if(Fluid())return Litres;
    int32 N=0;for(const auto& Bin:Bins)N+=Bin.Units;
    return N;
}
void AFWTerminal::Feed()
{
    // Do not hold our own lock while asking an upstream actor for items.
    {FScopeLock Guard(&Lock);if(Launcher())BlockedCube=nullptr;if(bStop)return;}
    if(!Inlet || !Inlet->IsConnected())return;
    auto* Source=Inlet->GetConnection();if(!Source)return;
    TArray<FInventoryItem> Items;
    if(!Source->Factory_PeekOutput(Items))return;
    for(const FInventoryItem& I:Items)
    {
        const FWItem K=I.GetItemClass();
        if(!K || I.HasState())continue;
        if(Launcher())
        {
            FScopeLock Guard(&Lock);
            if(!UFWPackage::FromPack(K)){BlockedCube=K;continue;}
            if(!CanQueueCube())return;
        }
        else
        {
            auto* Pack=UFWPackage::Lookup(K);
            if(!Pack || Pack->bPipe)continue;
            // The feed limit is shared by complete batches. A mix of remnants
            // must never prevent an existing kind from reaching 50.
            FScopeLock Guard(&Lock);
            if(StockCount()>=FWPlan::FeedLimit)
            {
                const auto* B=Bins.FindByPredicate([&](const FFWBatch& Row){return Row.Kind==K;});
                if(B && B->Units>=FWPlan::SolidBatch)return;
            }
        }
        FInventoryItem Got;
        float Offset=0.f;
        if(!Source->Factory_GrabOutput(Got,Offset,K))continue;
        FScopeLock Guard(&Lock);
        if(Launcher()){Ready.Add(Got.GetItemClass());return;}
        auto* Bin=Bins.FindByPredicate([&](const FFWBatch& B){return B.Kind==Got.GetItemClass();});
        if(!Bin){Bin=&Bins.AddDefaulted_GetRef();Bin->Kind=Got.GetItemClass();}
        ++Bin->Units;
        return;
    }
}
void AFWTerminal::Operate(double Dt)
{
    if(bStop || Ready.Num()>=FWPlan::ShellLimit)return;
    if(!Sealing)
    {
        if(Fluid())
        {
            if(Litres<FWPlan::FluidBatch || !UFWPackage::Lookup(Liquid))return;
            Sealing=Liquid;
            Litres-=FWPlan::FluidBatch;
            if(!Litres)Liquid=nullptr;
        }
        else
        {
            const int32 I=Bins.IndexOfByPredicate([](const FFWBatch& B){return B.Units>=FWPlan::SolidBatch;});
            if(I==INDEX_NONE)return;
            FFWBatch Chosen=Bins[I];
            if(!UFWPackage::Lookup(Chosen.Kind))return;
            Bins.RemoveAt(I);
            Sealing=Chosen.Kind;
            Chosen.Units-=FWPlan::SolidBatch;
            if(Chosen.Units>0)Bins.Add(Chosen);
        }
        SealTime=0.;
    }
    SealTime+=Dt;
    if(SealTime>=FWPlan::Interval)
    {
        if(auto* P=UFWPackage::Lookup(Sealing))
        {
            Ready.Add(P->GetClass());Meter(P->bPipe);Sealing=nullptr;SealTime=0.;
        }
    }
}
FWItem AFWTerminal::Output(FWItem Filter,int32& Index)const
{
    Index=INDEX_NONE;
    if(Packer())
    {
        if(!Ready.IsEmpty() && (!Filter || Ready[0]==Filter)){Index=0;return Ready[0];}
    }
    else if(Type==EFWModel::SolidReceiver)
    {
        for(int32 I=0;I<Bins.Num();++I)if(Bins[I].Units>0 && (!Filter || Filter==Bins[I].Kind))
        { Index=I;return Bins[I].Kind; }
    }
    return nullptr;
}
bool AFWTerminal::Factory_PeekOutput_Implementation(const UFGFactoryConnectionComponent* Port,TArray<FInventoryItem>& Items,FWItem Filter)const
{
    FScopeLock Guard(&Lock);
    if(!HasAuthority() || !Running() || !Outlets.Contains(Port))return false;
    int32 Index;
    if(FWItem K=Output(Filter,Index)){Items.Emplace(K);return true;}
    return false;
}
bool AFWTerminal::Factory_GrabOutput_Implementation(UFGFactoryConnectionComponent* Port,FInventoryItem& Item,float& Offset,FWItem Filter)
{
    FScopeLock Guard(&Lock);
    if(!HasAuthority() || !Running() || !Outlets.Contains(Port))return false;
    int32 Index;
    const FWItem K=Output(Filter,Index);if(!K)return false;
    Item=FInventoryItem(K);Offset=0.f;
    if(Packer())Ready.RemoveAt(Index);
    else if(--Bins[Index].Units==0)Bins.RemoveAt(Index);
    return true;
}
void AFWTerminal::Factory_Tick(float Dt)
{
    Super::Factory_Tick(Dt);
    if(!HasAuthority() || !Running())return;
    if(Inlet)Feed();
    FScopeLock Guard(&Lock);
    for(int32 J=0;J<Pipes.Num();++J)
    {
        auto& Pipe=Pipes[(NextPipe+J)%Pipes.Num()];
        if(!Pipe->IsConnected())continue;
        FWItem K=Pipe->GetFluidDescriptor();
        if(!K || (Liquid && K!=Liquid))continue;
        if(Packer())
        {
            const auto* Def=UFWPackage::Lookup(K);
            if(bStop || !Def || !Def->bPipe || Litres>=2*FWPlan::FluidBatch)continue;
            FInventoryStack Stack;
            if(Pipe->Factory_PullPipeInput(Dt,Stack,K,2*FWPlan::FluidBatch-Litres) && Stack.HasItems())
            {Liquid=K;Litres+=Stack.NumItems;}
        }
        else if(Litres>0 && K==Liquid)
        {
            const int32 Out=Pipe->Factory_PushPipeOutput(Dt,FInventoryStack(Litres,Liquid));
            Litres-=FMath::Clamp(Out,0,Litres);
            if(!Litres)Liquid=nullptr;
            const int32 Count=(Litres+FWPlan::FluidBatch-1)/FWPlan::FluidBatch;
            if(FluidCells.Num()>Count)FluidCells.RemoveAt(0,FluidCells.Num()-Count,EAllowShrinking::No);
        }
    }
    NextPipe=(NextPipe+1)%4;
    if(Packer())Operate(Dt);
}
bool AFWTerminal::Compatible(FWItem What)const
{
    const UFWPackage* P=UFWPackage::Lookup(What);
    if(!Receiver() || !P || P->bPipe!=Fluid())return false;
    if(!Fluid())return true;
    if((Litres>0 && Liquid!=What) || (Incoming>0 && IncomingType!=What))return false;
    for(const auto& Pipe:Pipes)
        if(Pipe->IsConnected() && Pipe->GetFluidDescriptor() && Pipe->GetFluidDescriptor()!=What)return false;
    return true;
}
bool AFWTerminal::SwitchFilter(FWItem What)
{
    if(!HasAuthority())return false;
    FScopeLock Guard(&Lock);
    if(Filters.RemoveSingle(What)>0)
    {
        Demands.RemoveAll([&](const FFWDemand& D){return D.Kind==What;});
        return true;
    }
    if(!Compatible(What))return false;
    if(Fluid()){Filters.Reset();Demands.Reset();}
    Filters.Add(What);return true;
}
EFWGate AFWTerminal::Intake(FWItem What,int32& Free)const
{
    // The panel reports the very same checks that control reservations.
    FScopeLock Guard(&Lock);
    Free=0;
    if(!Filters.Contains(What))return EFWGate::WrongKind;
    if(!Running() || bStop)return EFWGate::Offline;
    if(!Compatible(What))return EFWGate::Conflict;
    Free=FWPlan::FreeSlots(Fluid(),Bins.Num(),Litres,Incoming);
    if(bNetworked)
    {
        const int32 Gap=DemandGap(What);
        Free=FMath::Min(Free,Gap);
        if(!Gap)return EFWGate::Satisfied;
    }
    return Free>0?EFWGate::Ready:EFWGate::Full;
}
EFWGate AFWTerminal::RouteFor(FWItem What)const
{
    if(bDeepSpace)return UFWPackage::Lookup(What)?EFWGate::Ready:EFWGate::WrongKind;
    EFWGate Best=EFWGate::NoTarget;
    int32 Free=0;
    auto Visit=[&](AFWTerminal* T)
    {
        if(!IsValid(T) || T->GetIsDismantled() || !T->Receiver())return;
        const auto State=T->Intake(What,Free);
        if(State>Best)Best=State;
    };
    if(bNetworked)
    {
        if(auto* Net=GetWorld()->GetSubsystem<UFWNetwork>())
            if(const auto* Ports=Net->ChannelPorts(Channel))
                for(const auto& Ptr:*Ports){Visit(Ptr.Get());if(Best==EFWGate::Ready)break;}
    }
    else for(const auto& Ptr:Stations){Visit(Ptr.Get());if(Best==EFWGate::Ready)break;}
    return Best;
}
int32 AFWTerminal::Capacity(FWItem What)const
{
    int32 Free=0;
    Intake(What,Free);
    return Free;
}
int32 AFWTerminal::Reserve(FWItem What)
{
    FScopeLock Guard(&Lock);
    if(!Capacity(What))return INDEX_NONE;
    uint32 Mask=ReservedMask;
    for(const int32 N:FluidCells)if(N>=0 && N<FWPlan::Slots)Mask|=1u<<N;
    for(const auto& Bin:Bins)Mask|=1u<<Bin.Slot;
    for(int32 I=0;I<FWPlan::Slots;++I)
        if(!(Mask&(1u<<I))){Book(What,I);return I;}
    return INDEX_NONE;
}
bool AFWTerminal::Unpack(const FFWManifest& M)
{
    FScopeLock Guard(&Lock);
    // Accepted shipments keep their destination after a filter change or power outage.
    if(!bReady || !Compatible(M.Raw) || M.Slot<0 || M.Slot>=FWPlan::Slots)return false;
    if(Fluid())
    {
        if(Litres+FWPlan::FluidBatch>FWPlan::Tank || FluidCells.Contains(M.Slot))return false;
        FluidCells.Add(M.Slot);
        Liquid=M.Raw;Litres+=FWPlan::FluidBatch;bPrime=true;
    }
    else
    {
        if(Bins.ContainsByPredicate([&](const FFWBatch& B){return B.Slot==M.Slot;}))return false;
        auto& B=Bins.AddDefaulted_GetRef();B.Slot=M.Slot;B.Kind=M.Raw;B.Units=FWPlan::SolidBatch;
    }
    Release(M.Raw,M.Slot);
    Meter(Fluid());
    return true;
}
