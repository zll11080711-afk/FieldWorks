// Cargo Launcher | static mesh attached to the centre of a shared, metre-wide shell.
// Include from a game module with FactoryGame, Core, CoreUObject and Engine dependencies.
#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Resources/FGItemDescriptor.h"

namespace FieldWorks::Payload
{
    inline constexpr double ShellCm = 100.0;
    inline constexpr double MaxContentsCm = 83.6;

    // The caller owns the components and assets. One pooled child per visible payload.
    // Update on the game thread when the original item type changes, never once per frame.
    // Shell geometry and its parent transform are deliberately out of scope here.
    inline bool SetContents(UStaticMeshComponent* Child,
                            TSubclassOf<UFGItemDescriptor> OriginalItem,
                            UStaticMesh* Droplet,
                            UStaticMesh* Fog,
                            const FName TintParameter = TEXT("FluidTint"))
    {
        check(IsInGameThread());
        if (!IsValid(Child)) return false;
        const auto Reset = [Child]() -> bool
        {
            Child->SetVisibility(false);
            Child->EmptyOverrideMaterials();
            Child->SetStaticMesh(nullptr);
            return false;
        };
        if (!OriginalItem) return Reset();

        UStaticMesh* Asset = nullptr;
        FLinearColor Tint = FLinearColor::White;
        const EResourceForm Form = UFGItemDescriptor::GetForm(OriginalItem);
        switch (Form)
        {
        case EResourceForm::RF_SOLID:
            Asset = UFGItemDescriptor::GetItemMesh(OriginalItem);
            break;
        case EResourceForm::RF_LIQUID:
            Asset = Droplet;
            Tint = UFGItemDescriptor::GetFluidColorLinear(OriginalItem);
            break;
        case EResourceForm::RF_GAS:
            Asset = Fog;
            Tint = UFGItemDescriptor::GetGasColorLinear(OriginalItem);
            break;
        default:
            return Reset();
        }
        if (!IsValid(Asset)) return Reset();

        const FBox Box = Asset->GetBoundingBox();
        if (!Box.IsValid || Box.Min.ContainsNaN() || Box.Max.ContainsNaN()) return Reset();
        const double Edge = Box.GetSize().GetMax();
        if (Edge < UE_KINDA_SMALL_NUMBER || !FMath::IsFinite(Edge)) return Reset();
        // Keep original small solids small. Centre even when an asset pivot is on the floor.
        const double Fit = MaxContentsCm / Edge;
        const double Uniform = Form == EResourceForm::RF_SOLID ? FMath::Min(1.0, Fit) : Fit;
        Child->EmptyOverrideMaterials();
        if (Child->GetStaticMesh() != Asset && !Child->SetStaticMesh(Asset)) return Reset();
        Child->SetRelativeTransform(FTransform(FQuat::Identity, -Box.GetCenter() * Uniform, FVector(Uniform)));
        Child->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Child->SetGenerateOverlapEvents(false);
        if (Form != EResourceForm::RF_SOLID)
        {
            auto* Material = Child->CreateDynamicMaterialInstance(0);
            if (!Material) return Reset();
            Material->SetVectorParameterValue(TintParameter, Tint);
        }
        Child->SetVisibility(true);
        return true;
    }
}
