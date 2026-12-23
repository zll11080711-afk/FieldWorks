#pragma once
#include "FWIcons.h"
#include "Input/Reply.h"

namespace FWStation
{
// Carry an address, never an inventory stack. Moving or closing the panel mid-drag
// does not remove cargo. The game thread rechecks ownership on the final drop.
struct FTransfer
{
    TWeakObjectPtr<AFWTerminal> Source;
    Kind Item;
    int32 Slot=INDEX_NONE;
    bool FromBag=false;
    bool Pack=false;
};
struct FCubeDrag final : FDragDropOperation
{
    DRAG_DROP_OPERATOR_TYPE(FCubeDrag,FDragDropOperation)
    FTransfer Payload;
    static TSharedRef<FCubeDrag> Start(const FTransfer& Value)
    {
        auto Op=MakeShared<FCubeDrag>();Op->Payload=Value;Op->Construct();return Op;
    }
    TSharedPtr<SWidget> GetDefaultDecorator()const override
    {
        auto Show=Payload.Item;
        if(auto* P=UFWPackage::FromPack(Show))Show=P->Material;
        return Fixed(68,68,Frame(Well,Picture(Show),FMargin(5),Orange,2));
    }
};
class SCargoArea final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCargoArea){}
        SLATE_DEFAULT_SLOT(FArguments,Content)
        SLATE_ARGUMENT(FTransfer,Value)
        SLATE_ARGUMENT(TFunction<void(const FTransfer&,bool)>,Pick)
        SLATE_ARGUMENT(TFunction<void(const FTransfer&)>,Drop)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Value=Args._Value;Pick=Args._Pick;Drop=Args._Drop;ChildSlot[Args._Content.Widget];
    }
    bool SupportsKeyboardFocus()const override{return bool(Pick);}
    FReply OnKeyDown(const FGeometry&,const FKeyEvent& E)override
    {
        if(Pick && (E.GetKey()==EKeys::Enter || E.GetKey()==EKeys::SpaceBar))
        {Pick(Value,true);return FReply::Handled();}
        return FReply::Unhandled();
    }
    FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E)override
    {
        if(!Pick || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        if(E.IsShiftDown() || E.IsControlDown()){Pick(Value,true);return FReply::Handled();}
        bPressed=true;
        return FReply::Handled().DetectDrag(AsShared(),EKeys::LeftMouseButton);
    }
    void OnMouseLeave(const FPointerEvent& E)override
    {
        bPressed=false;SCompoundWidget::OnMouseLeave(E);
    }
    FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E)override
    {
        if(!bPressed || !Pick || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        bPressed=false;Pick(Value,false);return FReply::Handled();
    }
    FReply OnMouseButtonDoubleClick(const FGeometry&,const FPointerEvent& E)override
    {
        if(Pick && E.GetEffectingButton()==EKeys::LeftMouseButton)
        {bPressed=false;Pick(Value,true);return FReply::Handled();}
        return FReply::Unhandled();
    }
    FReply OnDragDetected(const FGeometry&,const FPointerEvent& E)override
    {
        if(Pick && Value.Item && E.IsMouseButtonDown(EKeys::LeftMouseButton))
        {bPressed=false;return FReply::Handled().BeginDragDrop(FCubeDrag::Start(Value));}
        return FReply::Unhandled();
    }
    FReply OnDrop(const FGeometry&,const FDragDropEvent& E)override
    {
        if(Drop)if(auto Op=E.GetOperationAs<FCubeDrag>())
        {Drop(Op->Payload);return FReply::Handled();}
        return FReply::Unhandled();
    }
private:
    bool bPressed=false;
    FTransfer Value;
    TFunction<void(const FTransfer&,bool)> Pick;
    TFunction<void(const FTransfer&)> Drop;
};
}
