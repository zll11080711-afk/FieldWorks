#pragma once
#include "FWText.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace FWStation
{
// Console-only preference. Keep the game's locale, build menu and save untouched.
inline bool& PanelChinese()
{
    static bool Chinese=[]{
        bool Value=FieldWorks::Chinese();
        if(GConfig)GConfig->GetBool(TEXT("FieldWorks"),TEXT("ChinesePanel"),Value,GGameUserSettingsIni);
        return Value;
    }();
    return Chinese;
}
inline FString Language(const TCHAR* CN,const TCHAR* EN){return PanelChinese()?CN:EN;}
inline FText Translate(const TCHAR* CN,const TCHAR* EN){return FText::FromString(Language(CN,EN));}
using View=TSharedRef<SWidget>;
inline FText Txt(const FString& S){return FText::FromString(S);}
inline FLinearColor Grey(uint8 N,float A=1.f)
{
    auto C=FLinearColor::FromSRGBColor(FColor(N,N,N)); C.A=A;return C;
}
inline FLinearColor Steel(uint32 Hex,float Opacity=1.f)
{
    auto C=FLinearColor::FromSRGBColor(FColor((Hex>>16)&255,(Hex>>8)&255,Hex&255));
    C.A=Opacity;return C;
}
inline const auto Orange=Steel(0xfa9549);
inline const auto White=Steel(0xf6f7f9);
inline const auto Light=Steel(0xd6dce2);
inline const auto Muted=Steel(0xaebac6);
inline const auto Dark=Steel(0x181c21);
inline const auto Back=Steel(0x191d23,.985f);
inline const auto DeckColor=Steel(0x252b33);
inline const auto Edge=Steel(0x49535e);
inline const auto PanelTop=Steel(0x303943);
inline const auto Well=Steel(0x1b2128);
inline const auto Aqua=Steel(0x52d4ff);
inline const auto Leaf=Steel(0x85db9e);
inline const auto Danger=Steel(0xe5484d);
inline const auto Rose=Steel(0xff8588);
inline FSlateFontInfo Font(int32 Points,bool Bold=false)
{
    return FCoreStyle::GetDefaultFontStyle(Bold?"Bold":"Regular",Points);
}
inline TSharedRef<STextBlock> Text(const FString& S,int32 Size=13,FLinearColor Tint=White,bool Bold=false)
{
    return SNew(STextBlock).Text(Txt(S)).ColorAndOpacity(Tint).Font(Font(Size,Bold))
        .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}
inline View Box(FLinearColor Color,View Inner,FMargin Pad=FMargin(0),bool Round=false)
{
    static const FSlateRoundedBoxBrush Radius(FLinearColor::White,3.f);
    return SNew(SBorder).Padding(Pad).BorderImage(Round?&Radius:FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(Color)[Inner];
}
inline View Fixed(float X,float Y,View Inner)
{
    return SNew(SBox).WidthOverride(X).HeightOverride(Y)[Inner];
}
inline View High(float Height,View Inner)
{
    return SNew(SBox).HeightOverride(Height)[Inner];
}
inline View Middle(View Inner)
{
    return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Inner];
}
inline View Rule(FLinearColor Color=Grey(89),float H=1.f)
{
    return High(H,Box(Color,SNullWidget::NullWidget));
}

enum class Symbol:uint8 { Folder, Close, Power, Drone, Cargo, Inbound, Outbound, Fuel, Sort, Bag, Search, Dial, Return, Water, Berth, Cannon, Check, Edit, Alert, Plus, Minus, Link, Clock, Chip, List, Arrow };
class SMark final: public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMark):_Mark(Symbol::Cargo),_Side(22.f),_Tint(White){}
        SLATE_ARGUMENT(Symbol,Mark)
        SLATE_ARGUMENT(float,Side)
        SLATE_ARGUMENT(FLinearColor,Tint)
    SLATE_END_ARGS()
    void Construct(const FArguments& In)
    {
        Shape=In._Mark; Side=In._Side; Tint=In._Tint;
        SetVisibility(EVisibility::HitTestInvisible);
    }
    virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(Side);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        const auto Size=G.GetLocalSize();
        const float K=float(FMath::Min(Size.X,Size.Y)/24.);
        const FVector2f Base((Size.X-24*K)*.5f,(Size.Y-24*K)*.5f);
        auto Draw=[&](std::initializer_list<FVector2f> Vertices,float Width=2.f)
        {
            TArray<FVector2f> P;
            P.Reserve(int32(Vertices.size()));
            for(auto V:Vertices) P.Add(Base+K*V);
            FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(P),ESlateDrawEffect::None,
                Tint*Style.GetColorAndOpacityTint(),true,FMath::Max(1.f,Width*K));
        };
        switch(Shape)
        {
            case Symbol::Cannon:
                Draw({{2,21},{22,21}},2.1f);Draw({{5,18},{8,11},{13,11},{17,18},{5,18}},2);
                Draw({{5,9},{18,2},{21,6},{15,9},{14,7},{8,11},{5,9}},2.2f);
                Draw({{10,14},{11,14}},2.2f);break;
            case Symbol::Alert:
                Draw({{2,20},{12,3},{22,20},{2,20}},2.4f);Draw({{12,9},{12,14}},2.5f);Draw({{12,16},{12,18}},2.7f);break;
            case Symbol::Edit:
                Draw({{4,20},{5,15},{17,3},{21,7},{9,19},{4,20}},1.8f);Draw({{13,7},{17,11}},1.6f);break;
            case Symbol::Check:Draw({{3,12},{9,18},{21,5}},3);break;
            case Symbol::Plus:Draw({{12,4},{12,20}},2.3f);Draw({{4,12},{20,12}},2.3f);break;
            case Symbol::Minus:Draw({{4,12},{20,12}},2.3f);break;
            case Symbol::Link:
                Draw({{9,7},{9,2},{15,2},{15,7},{9,7}},1.9f);Draw({{12,7},{12,12},{5,12},{5,16}});
                Draw({{12,12},{19,12},{19,16}});Draw({{2,16},{8,16},{8,21},{2,21},{2,16}});
                Draw({{16,16},{22,16},{22,21},{16,21},{16,16}});break;
            case Symbol::List:
                for(float Y:{5.f,12.f,19.f}){Draw({{2,Y},{5,Y}},2.5f);Draw({{9,Y},{22,Y}},2.2f);}break;
            case Symbol::Clock:
                Draw({{12,2},{17,3},{21,7},{22,12},{21,17},{17,21},{12,22},{7,21},{3,17},{2,12},{3,7},{7,3},{12,2}});
                Draw({{12,6},{12,12},{16,15}});break;
            case Symbol::Chip:Draw({{3,3},{21,3},{21,21},{3,21},{3,3}});break;
            case Symbol::Arrow:Draw({{2,12},{21,12}});Draw({{15,6},{21,12},{15,18}});break;
            case Symbol::Folder:
                Draw({{2,21},{2,3},{9,3},{11,7},{22,7},{22,21},{2,21},{2,7},{11,7}},1.6f); break;
            case Symbol::Close: Draw({{5,5},{19,19}},3);Draw({{5,19},{19,5}},3);break;
            case Symbol::Power:
                Draw({{12,2},{8,12},{15,12},{10,22}},4.5f);Draw({{15,2},{11,11},{17,11},{10,22}},1.5f);break;
            case Symbol::Drone:
                Draw({{1,6},{8,6}},2.2f);Draw({{16,6},{23,6}},2.2f);
                Draw({{4,8},{4,12},{20,12},{20,8}},2.6f);
                Draw({{8,10},{16,10},{15,16},{9,16},{8,10}},2.3f);
                Draw({{9,16},{7,19},{5,19}});Draw({{15,16},{17,19},{19,19}});break;
            case Symbol::Cargo:
                Draw({{2,7},{12,2},{22,7},{22,17},{12,22},{2,17},{2,7},{12,12},{22,7}});
                Draw({{12,12},{12,22}});Draw({{7,5},{17,10}},1.5f);break;
            case Symbol::Inbound: case Symbol::Outbound:
            {
                Draw({{3,14},{3,20},{21,20},{21,14}});
                const float Y=Shape==Symbol::Inbound?15:3;
                Draw({{12,18-Y},{12,Y}},2.5f); Draw({{7,9},{12,Y},{17,9}},2.6f);
                break;
            }
            case Symbol::Fuel:
                Draw({{4,20},{4,4},{14,4},{14,20},{2,20},{16,20}});Draw({{5,10},{13,10}});
                Draw({{14,13},{17,13},{17,17},{20,17},{20,8},{17,5}});break;
            case Symbol::Bag:
                Draw({{3,21},{3,9},{5,6},{19,6},{21,9},{21,21},{3,21}});
                Draw({{9,6},{9,3},{15,3},{15,6}});Draw({{7,20},{7,13},{17,13},{17,20}});break;
            case Symbol::Sort:
                Draw({{6,3},{6,20}},2.5f);Draw({{2,15},{6,20},{10,15}},2.5f);
                Draw({{11,5},{23,5}},2.5f);Draw({{11,10},{20,10}},2.5f);Draw({{11,15},{17,15}},2.5f);break;
            case Symbol::Search:
                Draw({{15,15},{21,21}},3);Draw({{4,5},{8,3},{12,3},{16,6},{17,10},{15,15},{10,17},{6,16},{3,12},{3,8},{4,5}});break;
            case Symbol::Dial:
                Draw({{3,17},{3,11},{6,6},{12,4},{18,6},{21,11},{21,17}});Draw({{9,18},{17,9}},2.5f);break;
            case Symbol::Return:
                Draw({{8,4},{2,10},{8,16}});Draw({{2,10},{17,10},{21,14},{21,20}});break;
            case Symbol::Water:
                Draw({{12,2},{19,13},{19,17},{16,21},{12,22},{8,21},{5,17},{5,13},{12,2}});Draw({{9,14},{9,16},{11,18}});break;
            case Symbol::Berth:
                Draw({{2,16},{4,20},{20,20},{22,16}});Draw({{8,3},{8,15}});Draw({{16,3},{16,15}});Draw({{8,9},{16,9}});break;
        }
        return Layer;
    }
private:
    Symbol Shape;
    float Side;
    FLinearColor Tint;
};
inline View Mark(Symbol Shape,float Size=22,FLinearColor Tint=White)
{
    return Fixed(Size,Size,SNew(SMark).Mark(Shape).Side(Size).Tint(Tint));
}


inline View Frame(FLinearColor Color,View Inside,FMargin Pad=FMargin(0),FLinearColor Stroke=Edge,float Weight=1.f)
{
    return Box(Stroke,Box(Color,Inside,Pad,true),FMargin(Weight),true);
}
inline View Dot(FLinearColor Color,float Width=10.f)
{
    static const FSlateRoundedBoxBrush Ball(FLinearColor::White,4.f);
    return Fixed(Width,Width,SNew(SBorder).BorderImage(&Ball).Padding(0).BorderBackgroundColor(Color));
}
enum class KeyTone:uint8 { Base, Flat, Active, Hazard, Check, Low, Tab, Positive };
inline const FButtonStyle* KeyStyle(KeyTone Tone)
{
    auto Make=[](FLinearColor Idle,FLinearColor Hover,FLinearColor Down,FLinearColor Outline)
    {
        return FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(Idle,5.f,Outline,1.f))
            .SetHovered(FSlateRoundedBoxBrush(Hover,5.f,Light.CopyWithNewOpacity(.52f),1.f))
            .SetPressed(FSlateRoundedBoxBrush(Down,5.f))
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
    };
    static const FButtonStyle Styles[]={
        Make(Steel(0x343d47),Steel(0x485666),Well,Steel(0x535e6a)),
        Make(FLinearColor::Transparent,Steel(0x333d47),Well,FLinearColor::Transparent),
        Make(Orange,Steel(0xffb265),Steel(0xe98933),Steel(0xffb267)),
        Make(Danger,Steel(0xf15960),Steel(0xc73941),Steel(0xff787e)),
        Make(Steel(0x45362c),Steel(0x564334),Well,Steel(0x986238)),
        Make(Well,Steel(0x303945),Dark,Edge),
        Make(Steel(0x20262e),Steel(0x333d48),Well,Steel(0x39434e)),
        Make(Steel(0x233c32),Steel(0x285640),Well,Steel(0x4f976d))
    };
    return &Styles[int32(Tone)];
}
inline View Press(View Body,TFunction<void()> Click,KeyTone Tone=KeyTone::Base,FMargin Padding=FMargin(0))
{
    return SNew(SButton).ButtonStyle(KeyStyle(Tone)).ContentPadding(Padding)
        .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
        .OnClicked_Lambda([Fn=MoveTemp(Click)]{Fn();return FReply::Handled();})[Body];
}
inline View KeyLabel(const FString& Label,Symbol Icon,TFunction<void()> Click,
    KeyTone Tone=KeyTone::Base,int32 Size=14,FLinearColor Tint=White)
{
    auto Ink=Tone==KeyTone::Active?Dark:Tint;
    return Press(Middle(SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Icon,Size+5.f,Ink)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0,0,0)[Text(Label,Size,Ink,true)]),MoveTemp(Click),Tone);
}
inline View KeyText(const FString& Label,TFunction<void()> Click,KeyTone Tone=KeyTone::Base,int32 Size=14,FLinearColor Tint=White)
{
    return Press(Middle(Text(Label,Size,Tone==KeyTone::Active?Dark:Tint,true)),MoveTemp(Click),Tone);
}
inline View KeyIcon(Symbol Icon,TFunction<void()> Click,KeyTone Tone=KeyTone::Base,float Side=19,FLinearColor Tint=White)
{
    return Press(Middle(Mark(Icon,Side,Tint)),MoveTemp(Click),Tone);
}
inline const FEditableTextBoxStyle* EditStyle()
{
    static const auto Style=FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    static const auto Field=FEditableTextBoxStyle(Style).SetFont(Font(14)).SetForegroundColor(White)
        .SetBackgroundImageNormal(FSlateRoundedBoxBrush(Well,4.f,Edge,1.f))
        .SetBackgroundImageHovered(FSlateRoundedBoxBrush(Steel(0x283039),4.f,Muted,1.f))
        .SetBackgroundImageFocused(FSlateRoundedBoxBrush(Well,4.f,Orange,1.f))
        .SetPadding(FMargin(10,3));
    return &Field;
}
class SLevelBar final: public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLevelBar){}
    SLATE_END_ARGS()
    void Construct(const FArguments&){ SetVisibility(EVisibility::HitTestInvisible); }
    void Set(double Percent,double Inbound=0.)
    {
        float Next=FMath::Clamp(float(Percent),0.f,1.f);
        float Extra=FMath::Clamp(float(Inbound),0.f,1.f-Next);
        if(Next==Value && Extra==Booked)return;
        Value=Next;Booked=Extra;Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(12,12);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle&,bool) const override
    {
        const float W=G.GetLocalSize().X,H=G.GetLocalSize().Y;
        if(W<1 || H<1)return Layer;
        auto Slice=[&](int32 L,float Ratio,FLinearColor A,FLinearColor B)
        {
            const float Span=W*Ratio;if(Span<1.f)return;
            TArray<FSlateGradientStop> Stops;
            Stops.Emplace(FVector2f(0,0),A);Stops.Emplace(FVector2f(Span,0),B);
            FSlateDrawElement::MakeGradient(Out,L,G.ToPaintGeometry(FVector2f(Span,H),FSlateLayoutTransform()),
                MoveTemp(Stops),Orient_Vertical,ESlateDrawEffect::None,FVector4f(3.f));
        };
        Slice(Layer,1.f,Steel(0x414d59),Steel(0x414d59));
        if(Booked>0.)Slice(Layer+1,Value+Booked,Steel(0xe0843b),Steel(0xffb561));
        Slice(Layer+2,Value,Steel(0x22bbed),Steel(0x82edff));
        return Layer+2;
    }
private:
    float Value=0,Booked=0;
};
} // FWStation
