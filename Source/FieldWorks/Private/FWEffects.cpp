#include "FWTerminal.h"
#include "FWAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// Localized short-lived effects. FX meshes have a per-vertex density ramp in UV0.
// Pose is in cm relative to the building. Never parent a departing shock front to the moving turret.
void AFWTerminal::UpdateEffects(double Time,bool Near,const FVector& Eye)
{
    using namespace FWPlan;
    const bool Detailed=Near && FVector::DistSquared(Eye,GetActorLocation())<FMath::Square(10600.);
    uint16 Mask=0;
    auto Put=[this,&Mask](int32 Id,const TCHAR* Mesh,const FVector& P,const FRotator& R,const FVector& Scale,
                         double Power,const FLinearColor& Color)
    {
        if(Power<=.001)return;
        if(Bursts.IsEmpty())Bursts.SetNum(14);
        auto& Slot=Bursts[Id];
        if(!Slot)
        {
            UStaticMesh* Asset=FieldWorks::BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),FString(TEXT("SM_FX_"))+Mesh);
            if(!Asset)return;
            auto* C=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
            C->SetupAttachment(GetRootComponent());
            C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetStaticMesh(Asset);
            C->SetVisibility(false);C->RegisterComponent();
            if(auto* Material=C->CreateDynamicMaterialInstance(0))Material->SetVectorParameterValue(TEXT("Hue"),Color);
            Slot=C;
        }
        UMaterialInstanceDynamic* Driver=Cast<UMaterialInstanceDynamic>(Slot->GetMaterial(0));
        if(!Driver)return;
        Slot->SetRelativeTransform(FTransform(R,P,Scale));
        Driver->SetScalarParameterValue(TEXT("Signal"),float(Power));
        Mask|=uint16(1u<<Id);
        if(!Slot->GetVisibleFlag())Slot->SetVisibility(true);
    };
    if(Detailed)
    {
        const FRotator Yaw(0,-Bearing,0),Axis(Elevation,-Bearing,0);
        const auto& Space=GetActorTransform();
        for(int32 S=0;S<2;++S)
        {
            const int32 Offset=7*S;
            const bool Left=S==0;
            const double Sign=Left?1.:-1.,Age=Left?OpenLeft:OpenRight;
            const double Q=ChargeFor(Left);
            const FVector Pivot=Yaw.RotateVector(FVector(0,-Sign*RailY,RailZ));
            if(Age>.474 && Age<1.036)
            {
                for(const auto& M:Loads)
                {
                    if(!M.bShot || M.bLeft!=Left || M.Age>=1.05)continue;
                    const FVector OriginLocal=Space.InverseTransformPosition(M.Start);
                    const FVector Out=Space.InverseTransformVectorNoScale(M.Direction);
                    const FRotator Dir=Out.Rotation();
                    for(int32 I=0;I<2;++I)
                    {
                        const double U=Unit((Age-(I?.704:.641))/.317);
                        const double Size=.839+1.49*(1.-(1.-U)*(1.-U));
                        const double Strength=(I?1.82:2.74)*Phase(U,0.,.106)*(1.-Phase(U,.114,1.));
                        Put(Offset+I,TEXT("Wave"),OriginLocal+Out*(1576.4+528.7*U+(I?81.2:0.)),Dir,
                            FVector(.94+.3*U,Size,Size),Strength,FLinearColor(.70f,.91f,1.f));
                    }
                    const double K=Unit((Age-.612)/.126);
                    const double R=.58+.59*K;
                    Put(Offset+2,TEXT("Pulse"),OriginLocal+Out*1584.6,Dir,FVector(1.313,R,R),
                        28.*Phase(K,0.,.24)*(1.-Phase(K,.246,1.)),FLinearColor(.53f,.92f,1.f));
                    const FVector Here=M.PositionAt(M.Age);
                    const FVector Next=M.PositionAt(M.Age+.003);
                    const FVector Tangent=Space.InverseTransformVectorNoScale((Next-Here).GetSafeNormal());
                    Put(Offset+3,TEXT("Ion"),Space.InverseTransformPosition(Here)-44.8*Tangent,Tangent.Rotation(),
                        FVector(.46+Phase(Age,.59,.83),1.,1.),5.4*Phase(Age,.477,.627)*(1.-Phase(Age,.683,.877)),
                        FLinearColor(.087f,.622f,1.f));
                    break;
                }
            }
            const double VoltageFX=(Running()?Phase(Q,.76375,.89425):0.)+1.-Phase(Age,.19,.707);
            if(VoltageFX>.01)
            {
                FRandomStream RNG(int32(GetUniqueID()^uint32(FMath::FloorToInt(Time*14.))*73u^(Left?13u:86u)));
                const double X=580.3+467.7*RNG.FRand();
                const double Z=RNG.FRand()<.5f?-75.8:75.8;
                const double ArcScale=.778+.373*RNG.FRand();
                if(RNG.FRand()>.392f)
                    Put(Offset+4,TEXT("Arc"),Pivot+Axis.RotateVector(FVector(X,-127.7*Sign,Z)),Axis,
                        FVector(ArcScale,-Sign,.944),VoltageFX*(3.25+12.4*RNG.FRand()),FLinearColor(.197f,.727f,1.f));
            }
            // Reuse two short steam meshes per side; the rear grille stays passive.
            for(int32 Jet=0;Jet<2;++Jet)
            {
                const double U=(Age-VentStart(Jet))/PurgeDuration;
                if(U<=0. || U>=1.)continue;
                const double Rise=Phase(U,.171,1.);
                const FVector Mount(VentX(Jet),Jet?-8.3:8.3,VentZ);
                const FVector Vent=Pivot+Axis.RotateVector(Mount)+FVector(0.,0.,132.2*Rise);
                Put(Offset+5+Jet,TEXT("Steam"),Vent,FRotator(Elevation*(1.-Rise),-Bearing,0.),
                    FVector(.65+.831*U,.81+.815*U,.367+.785*Phase(U,0.,.503)),
                    1.23*Phase(U,0.,.088)*(1.-Phase(U,.208,1.)),FLinearColor(.64f,.76f,.815f));
            }
        }
    }
    // One short, fading wake. The shot spacing exceeds the sky flight,
    // so the corresponding barrel's ordinary ion mesh can be reused.
    if(!Loads.IsEmpty())for(const auto& M:Loads)
    {
        if(!M.bShot || !M.Disposing() || M.Age<.683)continue;
        const FVector Here=M.PositionAt(M.Age);
        if(FVector::DistSquared(Eye,Here)>FMath::Square(38000.))continue;
        const auto& Local=GetActorTransform();
        const FVector Dir=Local.InverseTransformVectorNoScale(M.Direction);
        const double Progress=Phase(M.Age,.683,1.92);
        Put((M.bLeft?0:7)+3,TEXT("Ion"),Local.InverseTransformPosition(Here)-44.8*Dir,Dir.Rotation(),
            FVector(1.46+3.45*Progress,1.,1.),(5.4+2.*Progress)*(1.-Phase(M.Age,2.32,M.Duration-.18)),
            FLinearColor(.087f,.622f,1.f));
    }
    for(int32 I=0;I<Bursts.Num();++I)
        if(!(Mask&(1u<<I)) && Bursts[I] && Bursts[I]->GetVisibleFlag())Bursts[I]->SetVisibility(false);
}
