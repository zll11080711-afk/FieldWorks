#include "FWNetwork.h"
#include "FWTerminal.h"
#include "FWPayloadVisual.h"
#include "FWAssets.h"
#include "FGConveyorChainActor.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "FGBuildableSubsystem.h"
#include "Engine/World.h"

// The normal conveyor owns and renders the shell. Only add nearby visual contents.
// Never edit the inventory, chain simulation, or renderer of a native conveyor.
void UFWNetwork::ShowBelts(float Dt,const FVector& Eye)
{
    if(!GetWorld() || GetWorld()->GetNetMode()==NM_DedicatedServer)return;
    Scan-=Dt;
    if(Scan<=0.)
    {
        Scan=.45f;Belts.Reset();
        // Most conveyor collision is instanced. Native buildable bounds keep the
        // actual belt owners even when a physics overlap only sees a proxy.
        TArray<AFGBuildable*> Found;
        if(auto* System=AFGBuildableSubsystem::Get(GetWorld()))
            System->GetCollidingBuildablesInBoundingBox(Found,FBox::BuildAABB(Eye,FVector(6100.)));
        for(auto* Buildable:Found)
            if(auto* Belt=Cast<AFGBuildableConveyorBase>(Buildable))Belts.Add(Belt);
    }
    int32 Used=0;
    TArray<FConveyorBeltItem*> Items;
    for(auto Ref:Belts)
    {
        if(Used>=128)break;
        auto* Belt=Ref.Get();if(!Belt || Belt->GetIsDismantled())continue;
        auto* Chain=Belt->GetConveyorChainActor();if(!IsValid(Chain))continue;
        Items.Reset();Belt->GetConveyorBeltItems(Items);
        for(const auto* I:Items)
        {
            if(Used>=128)break;
            if(!I)continue;
            auto* Cube=UFWPackage::FromPack(I->Item.GetItemClass());if(!Cube)continue;
            const FVector Pos=Chain->GetLocationAtDistanceAlongSpline(I->Offset,ESplineCoordinateSpace::World);
            if(Pos.ContainsNaN() || (Pos-Eye).SizeSquared()>FMath::Square(5600.))continue;
            const FVector Tangent=Chain->GetDirectionAtDistanceAlongSpline(I->Offset,ESplineCoordinateSpace::World);
            FRotator R=Tangent.Rotation();
            if(Belt->GetIsConveyorLift())R=FRotator(0,Belt->GetActorRotation().Yaw,0);
            const FTransform Parent(R,Pos+R.RotateVector(FVector(0,0,50)));
            if(!BeltArt.IsValidIndex(Used))
            {BeltArt.Add(nullptr);LastItem.Add(nullptr);Inner.Add(FTransform::Identity);}
            auto& Mesh=BeltArt[Used];
            if(!IsValid(Mesh.Get()) || !Mesh->IsRegistered())
            {
                auto* Owner=Members.IsEmpty()?nullptr:Members[0].Get();if(!Owner)continue;
                Mesh=NewObject<UStaticMeshComponent>(Owner,NAME_None,RF_Transient);
                Mesh->SetMobility(EComponentMobility::Movable);
                Mesh->SetGenerateOverlapEvents(false);Mesh->SetCanEverAffectNavigation(false);
                Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCastShadow(false);
                Mesh->RegisterComponent();
                LastItem[Used]=nullptr;
            }
            if(LastItem[Used]!=Cube->Material)
            {
                using namespace FieldWorks;
                Payload::SetContents(Mesh,Cube->Material,BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),TEXT("SM_Droplet")),
                                     BuildAsset<UStaticMesh>(TEXT("/FieldWorks/Models/"),TEXT("SM_Fog")));
                Inner[Used]=Mesh->GetRelativeTransform();LastItem[Used]=Cube->Material;
            }
            Mesh->SetWorldTransform(Inner[Used]*Parent);Mesh->SetVisibility(true);
            ++Used;
        }
    }
    for(;Used<BeltArt.Num();++Used)if(IsValid(BeltArt[Used].Get()))BeltArt[Used]->SetVisibility(false);
}
