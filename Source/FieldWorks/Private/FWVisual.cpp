#include "FWTerminal.h"
#include "FWAssets.h"
#include "FWPayloadVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/Scene.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
UStaticMesh* FWModel(const FString& Name)
{
    return FieldWorks::BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),TEXT("SM_")+Name);
}
FName FWN(const TCHAR* Name,int32 Index){return FName(*FString::Printf(TEXT("%s_%d"),Name,Index));}
FVector FWPoint(const FRotator& Rot,double X,double Y,double Z){return Rot.RotateVector(FVector(X,-Y,Z));}
}
void AFWTerminal::MakeParts()
{
    auto Add=[&](FName Key,FString Model)
    {
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(FName(*(TEXT("FWArt_")+Key.ToString())));
        Part->SetupAttachment(GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(!Model.Contains(TEXT("Beam")) && !Model.Contains(TEXT("Field")) && !Model.Contains(TEXT("Charge")) && !Model.Contains(TEXT("Trace")));
        Parts.Add(Key,Part);PartModels.Add(Key,Model);
    };
    if(Packer())
    {
        Add(TEXT("Probe"),Code()+TEXT("_Probe"));
        for(int32 I=0;I<4;++I)
        {
            Add(FWN(TEXT("Fork"),I),FString::Printf(TEXT("PFork%d"),I));
            Add(FWN(TEXT("Carriage"),I),TEXT("PCart"));
        }
    }
    if(Launcher())
    {
        Add(TEXT("Yoke"),TEXT("FC_Yoke"));
        for(int32 I=0;I<4;++I)Add(FWN(TEXT("Driver"),I),TEXT("FC_Pinion0"));
        for(int32 I=0;I<FWPlan::Shelves;++I)Add(FWN(TEXT("Plate"),I),TEXT("FC_Tray0"));
        for(int32 I=0;I<2;++I)
        {
            Add(FWN(TEXT("Drive"),I),TEXT("FC_Drive0"));
            for(const TCHAR* K:{TEXT("Rail"),TEXT("Run"),TEXT("Clamp"),TEXT("Guide"),TEXT("Sled"),TEXT("Latch"),TEXT("Sleeve"),TEXT("Ram"),TEXT("Cup"),TEXT("Charge"),TEXT("Trace")})
                Add(FWN(K,I),FString(I?TEXT("FC_R_"):TEXT("FC_L_"))+K);
            for(int32 J=0;J<FWPlan::LidCount;++J)
                Add(FWN(TEXT("Hood"),I+2*J),I?TEXT("FC_R_Hood"):TEXT("FC_L_Hood"));
        }
    }
    if(Receiver())
    {
        Add(TEXT("Field"),TEXT("RX_Field"));
        for(int32 I=0;I<6;++I)
            for(const TCHAR* K:{TEXT("Arm"),TEXT("Cylinder"),TEXT("Rod"),TEXT("Head"),TEXT("Beam")})
                Add(FWN(K,I),FString(TEXT("RX_"))+K);
    }
    MoveParts(0.);
}
void AFWTerminal::LoadParts()
{
    for(auto& P:Parts)if(P.Value && !P.Value->GetStaticMesh())
        P.Value->SetStaticMesh(FWModel(PartModels.FindChecked(P.Key)));
}
void AFWTerminal::MoveParts(double Time)
{
    using namespace FWPlan;
    auto Place=[&](FName Key,const FVector& P,const FRotator& R,bool Visible=true)
    {
        UStaticMeshComponent* C=Parts.FindRef(Key);
        if(!C)return;
        C->SetRelativeLocationAndRotation(P,R);
        if(C->GetVisibleFlag()!=Visible)C->SetVisibility(Visible);
    };
    const FRotator Flat=FRotator::ZeroRotator;
    const FVector Empty=FVector::ZeroVector;
    if(Packer())
    {
        const double Frame=SealTime*24.+1.,Close=ClampProgress(Frame);
        Place(TEXT("Probe"),FVector(262,0,272.9-52.3*ProbeProgress(Frame)),Flat);
        for(int32 I=0;I<4;++I)
        {
            const int32 S=I>=2?1:-1;
            FVector P(262.-S*(140.7+64.4*(1.-Close)),I%2?-114.3:114.3,99.4);
            Place(FWN(TEXT("Carriage"),I),P,Flat);
            Place(FWN(TEXT("Fork"),I),P+FVector(0,0,24.3),FRotator(-S*21.085*(1.-Close),0,0));
        }
    }
    else if(Launcher())
    {
        for(int32 I=0;I<Shelves;++I)
        {
            const auto P=Plate(LiftClock-LoadTime,I);
            Place(FWN(TEXT("Plate"),I),FVector(0,-P.Y,P.Z),Flat);
        }
        const double Theta=-((LiftClock-LoadTime-Entry)*Lift+100.-Bottom)/Radius;
        const auto A=AimNow();
        const double Angle=-A.Mid,Elev=A.Elevation;
        const FRotator Yaw(0,Angle,0),Full(Elev,Angle,0);
        Place(TEXT("Yoke"),Empty,Yaw);
        for(int32 J=0;J<4;++J)
        {
            const double X=(J==0 || J==3)?-PinionXY:PinionXY;
            Place(FWN(TEXT("Driver"),J),FVector(X,J<2?PinionXY:-PinionXY,285.),FRotator(0,PinionYaw(Angle),0));
        }
        for(int32 I=0;I<2;++I)
        {
            const bool Left=I==0;
            const double Sign=Left?1.:-1.;
            const FVector Pin=FWPoint(Yaw,0,RailY*Sign,RailZ);
            const FVector Start=FWPoint(Yaw,236.,RamY*Sign,432.);
            const FVector Stop=Pin+FWPoint(Full,347.,(RamY-RailY)*Sign,-52.);
            const FRotator Tilt=(Stop-Start).Rotation();
            const double Since=Left?OpenLeft:OpenRight;
            double Age=Since;
            for(const auto& M:Loads)if(M.bLeft==Left && !M.bShot && M.Age> -1.85){Age=M.Age;break;}
            const double Q=ChargeFor(Left);
            // Twelve-second storage ramps must not close the side gate before
            // the load cup has received its cube. The final lock keeps its 4 s clock.
            const auto Motion=Stroke(ChargeFor(Left,true),Since);
            const FVector Barrel=Pin+Full.Vector()*Motion.Extension;
            Place(FWN(TEXT("Drive"),I),FVector(0,-DriveAxis,I?Top:Bottom),FRotator(0,0,FMath::RadiansToDegrees(Theta)));
            Place(FWN(TEXT("Rail"),I),Pin,Full);
            Place(FWN(TEXT("Run"),I),Barrel,Full);
            Place(FWN(TEXT("Clamp"),I),Pin+Full.Vector()*Motion.Lock,Full);
            Place(FWN(TEXT("Guide"),I),Pin,Full);
            const FVector Crosshead=Pin+Full.Vector()*Motion.Recoil;
            Place(FWN(TEXT("Sled"),I),Crosshead,Full);
            for(int32 J=0;J<LidCount;++J)
            {
                const FVector Hinge=Pin+FWPoint(Full,HingeX+J*HingePitch,0.,HingeZ);
                Place(FWN(TEXT("Hood"),I+2*J),Hinge,FRotator(Elev+Louvre(Since,J),Angle,0));
            }
            Place(FWN(TEXT("Latch"),I),Pin+FWPoint(Full,0.,0.,-Motion.Latch),Full);
            Place(FWN(TEXT("Cup"),I),Pin,FRotator(TrayPitch(Age,Elev),Angle,0));
            Place(FWN(TEXT("Sleeve"),I),Start,Tilt);
            Place(FWN(TEXT("Ram"),I),Stop,Tilt);
            const FName FeedKey=FWN(TEXT("Charge"),I),RailKey=FWN(TEXT("Trace"),I);
            Place(FeedKey,Pin,Full,bNear);
            Place(RailKey,Barrel,Full,bNear);
            if(!bNear || !bReady || IsTemplate())continue;
            auto& Driver=Left?BankL:BankR;
            if(!Driver)
            {
                auto* Body=Parts.FindRef(FeedKey).Get();
                auto* Ext=Parts.FindRef(RailKey).Get();
                if(!Body || !Ext || !Body->GetMaterial(0))continue;
                Driver=UMaterialInstanceDynamic::Create(Body->GetMaterial(0),this);
                Body->SetMaterial(0,Driver);Ext->SetMaterial(0,Driver);
            }
            if(Driver)
            {
                Driver->SetScalarParameterValue(TEXT("Charge"),float(Q));
                Driver->SetScalarParameterValue(TEXT("Front"),float(Motion.Front));
                Driver->SetScalarParameterValue(TEXT("Flash"),float(Motion.Flash));
                Driver->SetScalarParameterValue(TEXT("Heat"),float(Motion.Heat));
                Driver->SetScalarParameterValue(TEXT("Standby"),Running()?float(.136+.049*FMath::Cos(Time*1.98+Sign)):0.f);
            }
        }
    }
    else
    {
        const double Azimuths[]={0,56,124,180,228,312};
        const double T=Time*Pi/3.;
        Place(TEXT("Field"),Empty,Flat,Running());
        for(int32 I=0;I<6;++I)
        {
            const double Beta=Azimuths[I],Rad=Beta*Pi/180.;
            const double Lean=(I>=4?19.75:(I==1 || I==2)?13.25:16.45)+4.35*FMath::Cos(T+Rad);
            const FRotator Yaw(0,-Beta,0),Tilt(-Lean,0,0);
            const FVector Shoulder(1098.1,0,555.1),Tip(-243.,0,263.1);
            const FVector H=Shoulder+Tilt.RotateVector(Tip);
            const FVector Butt(919.9,0,394.3);
            const FVector Pin=Shoulder+Tilt.RotateVector(Tip*.706+FVector(-Tip.Z,0,Tip.X).GetSafeNormal()*27.8);
            const double Pitch=-FMath::RadiansToDegrees(FMath::Atan2(Pin.X-Butt.X,Pin.Z-Butt.Z));
            const double Target=563.4+19.5*FMath::Sin(T+2.*Rad);
            const double Aim=FMath::RadiansToDegrees(FMath::Atan2(H.Z-Target,H.X-175.))-3.1*FMath::Cos(2.*T+Rad);
            const FVector Pivot=Yaw.RotateVector(H);
            Place(FWN(TEXT("Arm"),I),Yaw.RotateVector(Shoulder),FRotator(-Lean,-Beta,0));
            Place(FWN(TEXT("Cylinder"),I),Yaw.RotateVector(Butt),FRotator(Pitch,-Beta,0));
            Place(FWN(TEXT("Rod"),I),Yaw.RotateVector(Pin),FRotator(Pitch,-Beta,0));
            Place(FWN(TEXT("Head"),I),Pivot,FRotator(Aim,-Beta,0));
            Place(FWN(TEXT("Beam"),I),Pivot,FRotator(Aim,-Beta,0),Running() && bNear);
        }
    }
}
void AFWTerminal::Show(int32 Index,FWItem Raw,bool Boxed,const FVector& Local,const FRotator& Rot)
{
    if(!Raw || !bReady)return;
    if(!Cases.IsValidIndex(Index))Cases.SetNum(Index+1);
    auto& Item=Cases[Index];
    if(!Item.Mesh)
    {
        auto NewMesh=[&](USceneComponent* ParentNode)
        {
            auto* C=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
            C->SetupAttachment(ParentNode);C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);C->SetGenerateOverlapEvents(false);
            C->SetCastShadow(false);C->RegisterComponent();
            return C;
        };
        Item.Mesh=NewMesh(GetRootComponent());
        Item.Mesh->SetStaticMesh(FWModel(TEXT("Shell")));
        Item.Core=NewMesh(Item.Mesh);
    }
    Item.Mesh->SetRelativeLocationAndRotation(Local,Rot);
    Item.Mesh->SetVisibility(Boxed);
    if(Item.Kind!=Raw)
    {
        Item.Kind=Raw;
        FieldWorks::Payload::SetContents(Item.Core,Raw,FWModel(TEXT("Droplet")),FWModel(TEXT("Fog")));
    }
    else Item.Core->SetVisibility(Item.Core->GetStaticMesh()!=nullptr);
}
// Keep the working face readable underneath the trusses, even against a bright sky.
// Small lights are allocated only when a player approaches. Never render a shadow map.
void AFWTerminal::LightBay(const FVector& Eye)
{
    if(Receiver())return;
    const double Dist=FVector::Dist(Eye,GetActorLocation());
    const double Fade=Running() ? 1.-FWPlan::Phase(Dist,2250.,3300.) : 0.;
    auto Bay=[&](TObjectPtr<UPointLightComponent>& Lamp,FVector Here,float Radius,float Lumens)
    {
        if(!Lamp)
        {
            if(Fade<=0.)return;
            Lamp=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
            Lamp->SetupAttachment(GetRootComponent());
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetRelativeLocation(Here);
            Lamp->SetCastShadows(false);
            Lamp->SetVolumetricScatteringIntensity(0.f);
            Lamp->SetIntensityUnits(ELightUnits::Lumens);
            Lamp->SetLightColor(FLinearColor(.53f,.85f,1.f),false);
            Lamp->SetAttenuationRadius(Radius);
            Lamp->SetSourceRadius(24.f);
            Lamp->SetSoftSourceRadius(26.f);
            Lamp->SetIntensity(Lumens*Fade);
            Lamp->RegisterComponent();
        }
        if(Lamp->GetVisibleFlag()!=(Fade>0.))Lamp->SetVisibility(Fade>0.);
        if(Fade>0.)
        {
            if(!Lamp->GetRelativeLocation().Equals(Here,.25))Lamp->SetRelativeLocation(Here);
            if(FMath::Abs(Lamp->Intensity-Lumens*Fade)>1.)Lamp->SetIntensity(Lumens*Fade);
        }
    };
    if(Packer())Bay(TaskLight,{130.,95.,260.},345.f,964.f);
    else
    {
        Bay(TaskLight,{64.,27.,475.},470.f,845.f);
        Bay(BreechLight,{0.,-12.,1053.},442.f,1060.f);
        for(int32 I=0;I<2;++I)
        {
            const bool Left=I==0;
            const double Q=ChargeFor(Left);
            const auto State=FWPlan::Stroke(Q,Left?OpenLeft:OpenRight);
            auto& Lamp=Left?PulseL:PulseR;
            if(Q<.025 && State.Flash<.01)
            {
                if(Lamp && Lamp->GetVisibleFlag())Lamp->SetVisibility(false);
                continue;
            }
            const FVector Pin=FWPoint(FRotator(0,-Bearing,0),0.,Left?FWPlan::RailY:-FWPlan::RailY,FWPlan::RailZ);
            const FVector At=Pin+FRotator(Elevation,-Bearing,0).Vector()*(State.Flash>0.?1610.*State.Front:1470.*Q);
            Bay(Lamp,At,330.f,float(880.*Q*Q+2660.*State.Flash));
        }
    }
}
void AFWTerminal::RefreshArt(double Time,bool Near,const FVector& Eye)
{
    if(!bReady || GetNetMode()==NM_DedicatedServer)return;
    FScopeLock Guard(&Lock);
    using namespace FWPlan;
    if(Near || bNear)LightBay(Eye);
    const bool Changed=bNear!=Near;
    bNear=Near;
    if(Launcher()){UpdateEffects(Time,Near,Eye);UpdateAudio(Time,Near,Eye);}
    if(Changed || Near || (Launcher() && (bMoving || !Loads.IsEmpty() || NextFeed>1.e-6)))MoveParts(Time);
    int32 Visible=0;
    const FRotator Flat=FRotator::ZeroRotator;
    if(Packer() && Near)
    {
        if(Sealing)
        {
            const double Frame=1.+SealTime*24.;
            const double U=Phase(Frame,1.,17.),V=Phase(Frame,32.,48.);
            const double X=Fluid()?262.: -441.+703.*U;
            const double Height=Fluid()?162.:138.+24.*U;
            if(!Fluid() || Frame>=5.)Show(Visible++,Sealing,Frame>=25.,FVector(X+376.*V,0,Height-12.*V),Flat);
        }
        else if(!Ready.IsEmpty())if(auto* Def=UFWPackage::FromPack(Ready[0]))Show(Visible++,Def->Material,true,FVector(560.,0,150.),Flat);
    }
    else if(Launcher())
    {
        for(const auto& M:Loads)
        {
            if(M.bShot)
            {
                FVector Pos=M.PositionAt(M.Age);
                if((Pos-Eye).SizeSquared()>FMath::Square(38000.))continue;
                // Ease the offset, rather than fading the remaining distance twice.
                // Both sides use the same clock and reserved cell for position and angular velocity.
                const double Alpha=M.Disposing()?0.:CaptureBlend(M.Age,M.Duration);
                const FVector Tangent=M.PositionAt(M.Age+.003)-Pos;
                FQuat Rotation=(Tangent.IsNearlyZero()?M.Direction:Tangent).Rotation().Quaternion();
                if(Alpha>0. && IsValid(M.Port.Get()) && M.Slot>=0)
                {
                    const auto D=Drift(M.Slot,Time);
                    const auto& Space=M.Port->GetActorTransform();
                    Pos+=(Space.TransformPosition(FVector(D.X,D.Y,D.Z))-M.End)*Alpha;
                    const FQuat EndRot=Space.GetRotation()*FRotator(D.Pitch,D.Yaw,D.Roll).Quaternion();
                    Rotation=FQuat::Slerp(Rotation,EndRot,Alpha);
                }
                Show(Visible++,M.Raw,true,GetActorTransform().InverseTransformPosition(Pos),
                    (GetActorQuat().Inverse()*Rotation).Rotator());
            }
            else if(M.Age>=-LoadTime && Near)
            {
                auto P=FWPlan::Feed(M.Age,M.bLeft);
                const auto A=AimNow();
                const double Aligned=M.EntryHeading+FWPlan::Wrap(-A.Mid-M.EntryHeading);
                const double Yaw=Aligned*Phase(M.Age,-2.82,-2.13);
                Show(Visible++,M.Raw,true,FWPoint(FRotator(0,Yaw,0),0.,P.Y,P.Z),FRotator(TrayPitch(M.Age,A.Elevation),Yaw,0));
            }
        }
    }
    else if(Receiver() && Near)
    {
        const int32 Count=Fluid()?FluidCells.Num():Bins.Num();
        for(int32 I=0;I<Count;++I)
        {
            const auto D=Drift(Fluid()?FluidCells[I]:Bins[I].Slot,Time);
            Show(Visible++,Fluid()?Liquid:Bins[I].Kind,false,FVector(D.X,D.Y,D.Z),FRotator(D.Pitch,D.Yaw,D.Roll));
        }
    }
    for(int32 I=Visible;I<Cases.Num();++I)if(Cases[I].Mesh)
    {
        Cases[I].Mesh->SetVisibility(false);Cases[I].Core->SetVisibility(false);
    }
}
