#include "FWTerminal.h"
#include "FWNetwork.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"

void AFWTerminal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFWTerminal,View);
}

void AFWTerminal::PublishView(bool bForce)
{
    if(!HasAuthority()||GetNetMode()==NM_Standalone||!bReady)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(!bForce&&Now<NextSample)return;
    FScopeLock Hold(&Lock);
    // Simulations run at full speed only on the server. Busy launchers
    // publish keyframes, while a panel command always bypasses this delay.
    NextSample=Now+((Launcher()&&(!Loads.IsEmpty()||bMoving||NextFeed>0.||OpenLeft<5.||OpenRight<5.))||Sealing?.155:.32);
    FFWTerminalView V;
    V.Name=StationName;V.Number=StationNumber;V.Channel=Channel;
    V.bNetworked=bNetworked;V.bStop=bStop;V.bPairs=bPairs;V.bDeepSpace=bDeepSpace;
    V.bLegacyStopped=bLegacyStopped;V.bRunning=Running();
    V.Stations=Stations;V.Filters=Filters;V.Demands=Demands;
    V.Bins=Bins;V.FluidCells=FluidCells;V.Ready=Ready;
    V.Liquid=Liquid;V.Litres=Litres;V.BlockedCube=BlockedCube;
    V.Sealing=Sealing;V.SealTime=float(SealTime);
    if(Receiver()&&Incoming){
        V.AirborneMask=AirborneMask;
        V.IncomingAt.Append(IncomingAt,FWPlan::Slots);
    }
    for(int32 I=0;I<4;++I)V.Rate[I]=MinuteCubes((I&1)!=0,(I&2)!=0);
    if(Launcher()){
        V.Loads=Loads;
        V.Uranium=UraniumCubes;V.Plutonium=PlutoniumCubes;
        V.Others=OtherSolidCubes;V.Fluids=FluidCubes;
        V.GunHold=float(GunHold);V.LeftHold=float(LeftHold);V.RightHold=float(RightHold);
        V.OpenLeft=float(OpenLeft);V.OpenRight=float(OpenRight);
        V.Bearing=float(Bearing);V.Elevation=float(Elevation);
        V.LiftClock=float(LiftClock);V.NextFeed=float(NextFeed);
        V.bMoving=bMoving;V.SlewTime=float(SlewTime);V.SlewDuration=float(SlewDuration);
        V.StartYaw=float(Origin.Mid);V.StartPitch=float(Origin.Elevation);
        V.EndYaw=float(Goal.Mid);V.EndPitch=float(Goal.Elevation);
    }
    if(!bForce&&FFWTerminalView::StaticStruct()->CompareScriptStruct(&V,&View,0))return;
    FlushNetDormancy();
    View=MoveTemp(V);
    ForceNetUpdate();
}

void AFWTerminal::OnRep_View()
{
    if(HasAuthority())return;
    FScopeLock Hold(&Lock);
    const bool Refresh=StationName!=View.Name||StationNumber!=View.Number||bPairs!=View.bPairs||
        bDeepSpace!=View.bDeepSpace||bStop!=View.bStop||bLegacyStopped!=View.bLegacyStopped||
        bNetworked!=View.bNetworked||Channel!=View.Channel;
    const bool ChangedRoute=Channel!=View.Channel||bNetworked!=View.bNetworked;
    StationName=View.Name;StationNumber=View.Number;Channel=View.Channel;
    bNetworked=View.bNetworked;bStop=View.bStop;bPairs=View.bPairs;bDeepSpace=View.bDeepSpace;
    bLegacyStopped=View.bLegacyStopped;
    Stations=View.Stations;Filters=View.Filters;Demands=View.Demands;
    Bins=View.Bins;FluidCells=View.FluidCells;Ready=View.Ready;
    Liquid=View.Liquid;Litres=View.Litres;BlockedCube=View.BlockedCube;
    Sealing=View.Sealing;SealTime=View.SealTime;
    Incoming=0;IncomingType=nullptr;ReservedMask=0;AirborneMask=0;Booked.Reset();
    for(int32 I=0;I<FWPlan::Slots;++I){
        IncomingAt[I]=nullptr;
        if(View.IncomingAt.IsValidIndex(I)&&View.IncomingAt[I])
            Book(View.IncomingAt[I],I,(View.AirborneMask&(1u<<I))!=0);
    }
    Loads=View.Loads;
    UraniumCubes=View.Uranium;PlutoniumCubes=View.Plutonium;
    OtherSolidCubes=View.Others;FluidCubes=View.Fluids;
    GunHold=View.GunHold;LeftHold=View.LeftHold;RightHold=View.RightHold;
    OpenLeft=View.OpenLeft;OpenRight=View.OpenRight;
    Bearing=View.Bearing;Elevation=View.Elevation;
    LiftClock=View.LiftClock;NextFeed=View.NextFeed;
    bMoving=View.bMoving;SlewTime=View.SlewTime;SlewDuration=View.SlewDuration;
    Origin={View.StartYaw,View.StartPitch};Goal={View.EndYaw,View.EndPitch};
    ElapsedView=0.;
    if(ChangedRoute)if(auto* Network=GetWorld()->GetSubsystem<UFWNetwork>())Network->MarkRoutesDirty();
    if(Refresh)DirtyPanel();
}

// Predict only the visible part of a machine cycle, never a booking,
// inventory change, ignition, disposal or arrival. Bound stale animation.
void AFWTerminal::AdvanceView(double Dt)
{
    if(!Launcher()&&!Sealing)return;
    const double Step=FMath::Min(Dt,.42-ElapsedView);
    if(Step<=0.)return;
    ElapsedView+=Step;
    if(Packer()){
        if(Running()&&!bStop&&Sealing)SealTime=FMath::Min(FWPlan::Interval,SealTime+Step);
        return;
    }
    OpenLeft=FMath::Min(5.,OpenLeft+Step);OpenRight=FMath::Min(5.,OpenRight+Step);
    for(auto& M:Loads)if(M.bShot)M.Age=FMath::Min(M.Duration,M.Age+Step);
    if(!Running()||(bDeepSpace&&bStop&&!FinishingDelivery()))return;
    GunHold=FMath::Max(0.,GunHold-Step);LeftHold=FMath::Max(0.,LeftHold-Step);RightHold=FMath::Max(0.,RightHold-Step);
    if(bMoving&&SlewDuration>0.){
        SlewTime=FMath::Min(SlewDuration,SlewTime+Step);
        SetAim(FWPlan::Travel(Origin,Goal,SlewTime/SlewDuration));
    }
    bool Feed=NextFeed>1.e-6;
    for(auto& M:Loads)if(!M.bShot){M.Age=FMath::Min(0.,M.Age+Step);Feed=true;}
    if(Feed){LiftClock+=Step;NextFeed=FMath::Max(0.,NextFeed-Step);}
}
