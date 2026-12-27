#include "FWNetwork.h"
#include "FWTerminal.h"
#include "FWKinds.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

TStatId UFWNetwork::GetStatId()const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFWNetwork,STATGROUP_Tickables);
}
bool UFWNetwork::DoesSupportWorldType(EWorldType::Type Type)const
{
    return Type==EWorldType::Game || Type==EWorldType::PIE;
}
void UFWNetwork::Join(AFWTerminal* T)
{
    if(!T->HasAuthority()){
        Members.AddUnique(TWeakObjectPtr<AFWTerminal>(T));MarkRoutesDirty();return;
    }
    auto InUse=[&](int32 Id){
        for(auto W:Members)if(auto* Peer=W.Get();Peer && Peer!=T && Peer->Type==T->Type && Peer->StationNumber==Id)return true;
        return false;
    };
    if(T->StationNumber<1 || InUse(T->StationNumber))
    {
        int32 Number=1;while(InUse(Number))++Number;
        T->StationNumber=Number;
    }
    T->Channel=FMath::Clamp(T->Channel,0,9999);
    Members.AddUnique(TWeakObjectPtr<AFWTerminal>(T));MarkRoutesDirty();
}
void UFWNetwork::Leave(AFWTerminal* T)
{
    Members.Remove(TWeakObjectPtr<AFWTerminal>(T));MarkRoutesDirty();
}
void UFWNetwork::Recount()
{
    for(auto Entry:Members)if(auto* T=Entry.Get();T && T->Receiver())
    {
        FScopeLock Hold(&T->Lock);
        T->ReservedMask=0;T->AirborneMask=0;T->Incoming=0;T->IncomingType=nullptr;T->Booked.Reset();
        for(auto& Slot:T->IncomingAt)Slot=nullptr;
    }
    for(auto Entry:Members)if(auto* Gun=Entry.Get();Gun && Gun->Launcher())
    {
        FScopeLock Guard(&Gun->Lock);
        Gun->Stations.RemoveAll([](const TObjectPtr<AFWTerminal>& P){return !IsValid(P.Get()) || P->GetIsDismantled();});
        for(int32 I=Gun->Loads.Num()-1;I>=0;--I)
        {
            auto& M=Gun->Loads[I];
            // A missing receiver by itself never opts cargo into disposal.
            // Only a saved, explicitly typed ejection manifest may fly unreserved.
            if(M.Disposing())
            {
                if(Gun->UniversalTask(M) && (M.bShot || Gun->bDeepSpace))continue;
                if(auto* P=UFWPackage::Lookup(M.Raw))
                { Gun->Ready.Add(P->GetClass());Gun->Loads.RemoveAt(I); }
                continue;
            }
            auto* To=M.Port.Get();
            if(!IsValid(To) || To->GetIsDismantled())
            {
                // One record owns the cargo. Restoring it removes that record in the same operation.
                if(auto* P=UFWPackage::Lookup(M.Raw))
                { Gun->Ready.Add(P->GetClass());Gun->Loads.RemoveAt(I); }
                continue;
            }
            To->Book(M.Raw,M.Slot,M.bShot);
        }
    }
}
void AFWTerminal::ChangePairMode()
{
    FScopeLock Guard(&Lock);
    bPairs=!bPairs;
    for(auto& C:Cursors)C.bPartner=false;
}
bool AFWTerminal::WasteCube(FWItem Package)
{
    return Package==UFWPack_Desc_NuclearWaste::StaticClass() ||
           Package==UFWPack_Desc_PlutoniumWaste::StaticClass();
}
bool AFWTerminal::WasteCargo(FWItem Raw)
{
    const auto* P=UFWPackage::Lookup(Raw);
    return P && WasteCube(P->GetClass());
}
bool AFWTerminal::UniversalTask(const FFWManifest& M)const
{
    if(M.Port || !M.Disposing())return false;
    if(M.Task==EFWFlightTask::WasteDisposal)return WasteCargo(M.Raw);
    return UFWPackage::Lookup(M.Raw)!=nullptr;
}
bool AFWTerminal::FinishingDelivery()const
{
    return bDeepSpace && Loads.ContainsByPredicate([](const FFWManifest& M){return !M.Disposing();});
}
bool AFWTerminal::SwitchSpace(bool Enable)
{
    if(!HasAuthority() || !IsInGameThread() || !Launcher())return false;
    FScopeLock Guard(&Lock);
    if(Enable==bDeepSpace)return true;
    if(Enable)
    {
        // One click. Reserved freight finishes under its original contract,
        // while queued cubes and new input use the selected mode.
        bUniversalEjection=true;
        bLegacyStopped=false;
        if(!bReturning)ReturnPitch=FMath::Clamp(Elevation,FWPlan::MinPitch,FWPlan::FreightPitch);
    }
    else
    {
        // Switching back immediately restores each unshot ejection cube.
        // Already discharged shots remain independent and cannot be refunded.
        for(int32 I=Loads.Num()-1;I>=0;--I)
        {
            auto& M=Loads[I];
            if(M.bShot || !M.Disposing())continue;
            if(const auto* P=UFWPackage::Lookup(M.Raw))
            { Ready.Insert(P->GetClass(),0);Loads.RemoveAt(I); }
        }
    }
    bDeepSpace=Enable;bReturning=!Enable;ReviewAfter=0.;if(!FinishingDelivery())bMoving=false;BlockedCube=nullptr;
    ApplyPowerMode();
    return true;
}
bool AFWTerminal::QueueEjection()
{
    for(int32 I=0;I<Ready.Num();++I)
    {
        const auto* Box=UFWPackage::FromPack(Ready[I]);
        if(!Box || !UFWPackage::Lookup(Box->Material))continue;
        FFWManifest& M=Loads.AddDefaulted_GetRef();
        M.Task=EFWFlightTask::Ejection;
        M.Raw=Box->Material;M.Age=-FWPlan::LoadTime;
        M.bLeft=bNextLeft;bNextLeft=!bNextLeft;
        Ready.RemoveAt(I);NextFeed=FWPlan::Disposal.ShotInterval;
        return true;
    }
    return false;
}
bool AFWTerminal::Schedule()
{
    if(!Running() || bStop || NextFeed>1.e-6 || Ready.IsEmpty())return false;
    if(bDeepSpace)return !FinishingDelivery() && QueueEjection();
    if(bNetworked)return AutoSchedule();
    if(Stations.IsEmpty())return false;
    for(int32 J=0;J<Ready.Num();++J)
    {
        const FWItem Shell=Ready[J];
        UFWPackage* Def=UFWPackage::FromPack(Shell);if(!Def)continue;
        const FWItem Raw=Def->Material;
        FFWCursor* Cursor=Cursors.FindByPredicate([&](const FFWCursor& C){return C.Kind==Raw;});
        const int32 Last=Cursor?Stations.IndexOfByKey(Cursor->Previous):INDEX_NONE;
        auto Eligible=[&](int32 I){return Stations[I]->Capacity(Raw)>0;};
        const bool Finish=FWPlan::FinishPair(bPairs,Cursor && Cursor->bPartner,Last,bPairs && Last>=0 && Eligible(Last));
        const int32 Choice=Finish?Last:FWPlan::Next(Stations.Num(),Last,Eligible);
        if(Choice<0)continue;
        auto* Port=Stations[Choice].Get();
        int32 Quantity=0;
        for(auto K:Ready)if(K==Shell)++Quantity;
        const int32 Count=FWPlan::Quota(bPairs && !Finish,Quantity,Port->Capacity(Raw));
        const int32 Loaded=CommitTo(Port,Shell,Count);
        if(Loaded)
        {
            if(!Cursor){Cursor=&Cursors.AddDefaulted_GetRef();Cursor->Kind=Raw;}
            Cursor->Previous=Port;
            Cursor->bPartner=bPairs && !Finish && Loaded==1;
            return true;
        }
    }
    return false;
}
FWPlan::Aim AFWTerminal::AimNow()const{return {Bearing,Elevation};}
void AFWTerminal::SetAim(const FWPlan::Aim& A)
{
    Bearing=A.Mid;Elevation=A.Elevation;
}
double AFWTerminal::ChargeFor(bool Left,bool Mechanical)const
{
    const double Seconds=bDeepSpace && !Mechanical && !FinishingDelivery()?FWPlan::Disposal.ChargeSeconds:FWPlan::Recharge;
    double Remaining=Seconds;
    for(const auto& M:Loads)
        if(M.bLeft==Left && !M.bShot)Remaining=FMath::Min(Remaining,-M.Age);
    return FWPlan::Voltage(FMath::Max(Remaining,Left?LeftHold:RightHold),Seconds);
}
void AFWTerminal::StepAim(double Dt,const FFWManifest& Next)
{
    if(Next.Disposing())
    {
        SlewTo({Bearing,FWPlan::Disposal.Pitch},Dt);
        return;
    }
    bReturning=false;
    const FVector AimPoint=Next.Port->GetActorTransform().TransformPosition(FVector(0,0,620));
    const FVector Local=GetActorTransform().InverseTransformPosition(AimPoint);
    SlewTo(FWPlan::Solve(-Local.Rotation().Yaw,FWPlan::PitchFor(Local.Size2D(),Local.Z-FWPlan::RailZ)),Dt);
}
void AFWTerminal::SlewTo(const FWPlan::Aim& Wanted,double Dt)
{
    // No motion while the last cube is still inside an extended muzzle.
    if(FMath::Min(OpenLeft,OpenRight)<FWPlan::ClearTime)return;
    const auto Current=AimNow();
    if(!bMoving && FWPlan::Slew(Current,Wanted)<1.e-7){SetAim(Wanted);bMoving=false;return;}
    if(!bMoving || FWPlan::Slew(Goal,Wanted)>1.e-6)
    {
        Origin=Current;Goal=Wanted;SlewTime=0.;bMoving=true;
        SlewDuration=FMath::Max(.15,FWPlan::Slew(Origin,Goal));
    }
    SlewTime+=Dt;
    if(SlewTime>=SlewDuration){bMoving=false;SetAim(Goal);}
    else SetAim(FWPlan::Travel(Origin,Goal,SlewTime/SlewDuration));
}
bool AFWTerminal::Launch(FFWManifest& M)
{
    if(M.bShot || GunHold>1.e-6 || (M.bLeft?LeftHold:RightHold)>1.e-6 || bMoving)return false;
    if(M.Disposing())
    {
        if(!bDeepSpace || bStop || !UniversalTask(M) ||
           !FMath::IsNearlyEqual(Elevation,FWPlan::Disposal.Pitch,1.e-5))return false;
    }
    else if(!IsValid(M.Port.Get()) || M.Port->GetIsDismantled())return false;
    FWPlan::Aim A=AimNow();
    const double Yaw=-A.Mid;
    M.Start=GetActorTransform().TransformPosition(FRotator(0,Yaw,0).RotateVector(FVector(0,M.bLeft?-FWPlan::RailY:FWPlan::RailY,FWPlan::RailZ)));
    M.Direction=GetActorTransform().TransformVectorNoScale(FRotator(A.Elevation,Yaw,0).Vector());
    if(M.Disposing())
    {
        M.Duration=FWPlan::Disposal.FlightSeconds;
        M.End=M.PositionAt(M.Duration);
    }
    else
    {
        // Set the existing reservation in flight in the same step as ignition.
        // Recount() runs before the simulation, so waiting for it would leave
        // the receiver grid one frame behind the firing launcher.
        {
            FScopeLock DestinationLock(&M.Port->Lock);
            if(M.Slot>=0 && M.Slot<FWPlan::Slots)
                M.Port->AirborneMask|=M.Port->ReservedMask & (1u<<M.Slot);
        }
        M.End=M.Port->GetActorTransform().TransformPosition(FVector(0,0,620));
        M.Duration=FWPlan::ClearTime+FWPlan::Cruise(FVector::Dist(M.End,M.Start)*.01);
    }
    M.Age=0.;M.bShot=true;
    if(!M.Disposing())if(const auto* Shell=UFWPackage::Lookup(M.Raw))Meter(Shell->bPipe);
    GunHold=M.Disposing()?FWPlan::Disposal.ShotInterval:FWPlan::Interval;
    (M.bLeft?LeftHold:RightHold)=M.Disposing()?FWPlan::Disposal.ChargeSeconds:FWPlan::Recharge;
    (M.bLeft?OpenLeft:OpenRight)=0.;
    return true;
}
void AFWTerminal::Run(double Dt)
{
    FScopeLock Guard(&Lock);
    // Flights are independent of power once the projectile has departed.
    for(int32 I=Loads.Num()-1;I>=0;--I)
    {
        auto& M=Loads[I];
        if(!M.bShot)continue;
        M.Age+=Dt;
        if(M.Age<M.Duration)continue;
        if(M.Disposing())
        {
            // Only this transition consumes a cube. The live record and counters
            // are saved together; a reloaded flight cannot credit a second time.
            const auto* Box=UFWPackage::Lookup(M.Raw);
            if(!Box)continue;
            if(!UniversalTask(M)){Ready.Add(Box->GetClass());Loads.RemoveAt(I);continue;}
            if(Box->GetClass()==UFWPack_Desc_NuclearWaste::StaticClass())++UraniumCubes;
            else if(Box->GetClass()==UFWPack_Desc_PlutoniumWaste::StaticClass())++PlutoniumCubes;
            else if(Box->bPipe)++FluidCubes;
            else ++OtherSolidCubes;
            Meter(Box->bPipe,true);
            Loads.RemoveAt(I);
            continue;
        }
        if(!IsValid(M.Port.Get()))continue;
        if(M.Port->Unpack(M))Loads.RemoveAt(I);
        else if(auto* P=UFWPackage::Lookup(M.Raw))
        {
            // For example a new, incompatible pipe was connected after reservation.
            M.Port->Release(M.Raw,M.Slot);
            Ready.Add(P->GetClass());Loads.RemoveAt(I);
        }
    }
    // Stored energy is discharged on launch, even if the grid trips afterwards.
    OpenLeft=FMath::Min(5.,OpenLeft+Dt);OpenRight=FMath::Min(5.,OpenRight+Dt);
    ReviewAfter=FMath::Max(0.,ReviewAfter-Dt);
    // Pausing ejection must not strand a delivery promised before switching modes.
    if(!Running() || (bDeepSpace && bStop && !FinishingDelivery()))return;
    GunHold=FMath::Max(0.,GunHold-Dt);LeftHold=FMath::Max(0.,LeftHold-Dt);RightHold=FMath::Max(0.,RightHold-Dt);
    if(NextFeed<=1.e-6 && !Schedule() && !Loads.IsEmpty())NextFeed=FWPlan::Interval;
    FFWManifest* Lead=nullptr;
    for(auto& M:Loads)if(!M.bShot && (M.Disposing() || IsValid(M.Port.Get())))
    {
        Lead=&M;break;
    }
    if(Lead)
    {
        StepAim(Dt,*Lead);
        if(Lead->Age>=-1.e-6 && !Launch(*Lead))return;
    }
    else if(bDeepSpace)SlewTo({Bearing,FWPlan::Disposal.Pitch},Dt);
    else if(bReturning)
    {
        SlewTo({Bearing,ReturnPitch},Dt);
        if(!bMoving && FMath::IsNearlyEqual(Elevation,ReturnPitch,1.e-5))bReturning=false;
    }
    if(NextFeed>1.e-6 || Lead)
    {
        // The next available shelf is always a whole two seconds behind the previous one.
        NextFeed=FMath::Max(0.,NextFeed-Dt);
        LiftClock+=Dt; // Sprockets do not turn a whole number of revolutions in one shelf loop.
        for(auto& M:Loads)if(!M.bShot)
        {
            M.Age=FMath::Min(0.,M.Age+Dt);
            if(!M.bHasHeading && M.Age>=-2.82)
            {
                M.bHasHeading=true;
                M.EntryHeading=FWPlan::Wrap(-AimNow().Mid);
            }
        }
    }
}
void UFWNetwork::Step(double Dt)
{
    const int32 Count=Members.Num();if(!Count)return;
    for(int32 J=0;J<Count;++J)
        if(auto* T=Members[(Priority+J)%Count].Get();T && T->Launcher())T->Run(Dt);
}
void UFWNetwork::Tick(float Delta)
{
    if(Members.IsEmpty() || Delta<=0.f || !GetWorld())return;
    const bool Client=GetWorld()->GetNetMode()==NM_Client;
    if(Delay>0.){Delay-=Delta;return;}
    if(Members.RemoveAll([](const auto& T){return !T.IsValid();}))MarkRoutesDirty();
    if(Members.IsEmpty())return;
    Clock+=Delta;
    if(!Client){
        Recount();
        for(auto W:Members)if(auto* T=W.Get()){FScopeLock Guard(&T->Lock);T->RateClock+=Delta;}
        // Fixed steps keep launch events aligned to the two-second shelf spacing even under variable frame rates.
        Integrator+=FMath::Min(2.,double(Delta));
        while(Integrator+1.e-9>=1./60.){ Step(1./60.);Integrator-=1./60.; }
    }
    PrimeDelay-=Delta;VisualDelay-=Delta;
    const bool Check=PrimeDelay<=0.;
    if(Check){PrimeDelay=.5;Priority=(Priority+1)%Members.Num();}
    FVector Eye=FVector::ZeroVector;FRotator Look;
    if(auto* PC=GetWorld()->GetFirstPlayerController())PC->GetPlayerViewPoint(Eye,Look);
    for(auto Entry:Members)if(auto* T=Entry.Get())
    {
        if(Client)T->AdvanceView(Delta);
        else{
            if(Check || T->bPrime)T->Prime();
            T->PublishView();
        }
        const bool Close=FVector::DistSquared(Eye,T->GetActorLocation())<FMath::Square(15500.);
        if(Close || (T->Launcher() && !T->Loads.IsEmpty()) || VisualDelay<=0.)T->RefreshArt(Clock,Close,Eye);
    }
    ShowBelts(Delta,Eye);
    if(VisualDelay<=0.)VisualDelay=.25;
}
