#pragma once
#include "FWStationStyle.h"
#include "FWTerminal.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/Texture2D.h"

class AFGMinimapCaptureActor;

// Render only a compact snapshot, never walk factory inventories from Slate's paint path.
class SFWAtlas final : public SLeafWidget
{
public:
    using Ref=TWeakObjectPtr<AFWTerminal>;
    struct Pin {
        Ref Terminal;
        FVector2D UV=FVector2D::ZeroVector;
        FString Title,Detail;
        bool Gun=false,Pipe=false,Selected=false,Linked=false,Auto=false,Offline=false,Hazard=false;
    };
    SLATE_BEGIN_ARGS(SFWAtlas){}
    SLATE_END_ARGS()
    void Construct(const FArguments&,UWorld* W);
    TFunction<void(const TArray<Ref>&)> Pick;
    void Show(TArray<Pin>&& Items,const FVector& Player);
    void ResetView();
    void CenterOn(Ref Target);
    void Scale(double Factor,FVector2D Pivot={.5,.5});
    bool HasMap()const;
    virtual FVector2D ComputeDesiredSize(float) const override{return {704,704};}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override;
    virtual void OnMouseLeave(const FPointerEvent&) override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override;
private:
    using V=FVector2D;
    struct Group {V Pos=V::ZeroVector;TArray<int32> Pins;int32 Lead=0;bool Selected=false;};
    TArray<Pin> Points;
    TArray<Group> Groups;
    TWeakObjectPtr<AFGMinimapCaptureActor> Projection;
    TArray<TStrongObjectPtr<UTexture2D>> Resources;
    FSlateBrush Tiles[4];
    V Center{.5,.5},PlayerUV{0,0},CursorAt{-80,-80},PressedAt{},Before{};
    int32 Selected=INDEX_NONE;
    double Zoom=1.;
    bool Drag=false,Down=false;
    static constexpr double Side=704.;
    V Screen(V UV)const{return ((UV-Center)*Zoom+V(.5,.5))*Side;}
    void Regroup();
    void Clamp();
    int32 Hit(V P)const;
};
