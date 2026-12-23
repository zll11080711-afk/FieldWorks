#pragma once
#include "FWStationStyle.h"
#include "Resources/FGItemDescriptor.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Input/DragAndDrop.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/Paths.h"

namespace FWStation
{
using Kind=TSubclassOf<UFGItemDescriptor>;
inline FString NameOf(Kind Item)
{
    if(!Item)return Language(TEXT("未选择"),TEXT("Not set"));
    const FText Name=UFGItemDescriptor::GetItemName(Item);
    if(!PanelChinese())
    {
        if(const auto* Source=FTextInspector::GetSourceString(Name);Source && !Source->IsEmpty())return *Source;
    }
    else if(!FieldWorks::Chinese())
    {
        // Read the installed game's translation for this key, never change the global culture.
        static const auto Simplified=[]{
            FTextLocalizationResource Strings;
            Strings.LoadFromDirectory(FPaths::ProjectContentDir()/TEXT("Localization/AllStringTables/zh-Hans"),0);
            return Strings;
        }();
        if(const auto* Entry=Simplified.Entries.Find(FTextInspector::GetTextId(Name));Entry && Entry->LocalizedString)
            return *Entry->LocalizedString;
    }
    return Name.ToString();
}
inline FString FormatCount(int32 Amount,bool Fluid)
{
    return Fluid?FString::Printf(TEXT("%.2f m³"),Amount/1000.):FText::AsNumber(Amount).ToString();
}

// The game's item descriptors provide the images. Keep the texture and brush alive
// for the lifetime of the Slate image, including its optional drag preview.
struct FItemArt
{
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
    explicit FItemArt(UTexture2D* Image):Texture(Image)
    {
        Brush.SetResourceObject(Image);
        Brush.DrawAs=ESlateBrushDrawType::Image;
        Brush.ImageSize=FVector2f(64,64);
    }
};
inline View Picture(Kind Type,bool Big=false)
{
    auto* Image=Type && Big?UFGItemDescriptor::GetBigIcon(Type):nullptr;
    if(!Image && Type) Image=UFGItemDescriptor::GetSmallIcon(Type);
    if(!Image)return Middle(Mark(Symbol::Cargo,26,Grey(70)));
    auto Art=MakeShared<FItemArt>(Image);
    return SNew(SImage).Image_Lambda([Art]()->const FSlateBrush*{return &Art->Brush;});
}
inline View StackIcon(Kind Type,int32 Amount)
{
    auto Canvas=SNew(SOverlay);
    Canvas->AddSlot().Padding(1)[Picture(Type)];
    if(Amount>0)
    {
        const int32 Size=Amount>999?9:11;
        Canvas->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
            [Box(Orange,Text(FString::FromInt(Amount),Size,FLinearColor::White,true),FMargin(4,0),true)];
    }
    return Canvas;
}
}