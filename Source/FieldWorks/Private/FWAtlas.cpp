#include "FWAtlas.h"
#include "FGMapFunctionLibrary.h"
#include "FGMinimapCaptureActor.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/World.h"

void SFWAtlas::Construct(const FArguments&,UWorld* W)
{
    Projection=UFGMapFunctionLibrary::GetMinimapCaptureActor(W);
    SetCursor(EMouseCursor::GrabHand);
    SetVisibility(EVisibility::Visible);
    if(!Projection.IsValid())return;
    for(int32 I=0;I<4;++I){
        FString Tile=FString::Printf(TEXT("Map_%d-%d"),I%2,I/2);
        FString Path=TEXT("/Game/FactoryGame/Interface/UI/Assets/MapTest/SlicedMap/")+Tile+TEXT(".")+Tile;
        if(auto* Tex=LoadObject<UTexture2D>(nullptr,*Path)){
            Resources.Emplace(Tex);
            Tiles[I].SetResourceObject(Tex);
            Tiles[I].ImageSize=V(4096,4096);
            Tiles[I].DrawAs=ESlateBrushDrawType::Image;
        }
    }
}
bool SFWAtlas::HasMap()const{return Projection.IsValid()&&Resources.Num()==4;}
void SFWAtlas::Show(TArray<Pin>&& Items,const FVector& Player)
{
    Points=MoveTemp(Items);Selected=INDEX_NONE;
    if(Projection.IsValid()){
        PlayerUV=UFGMapFunctionLibrary::GetNormalizedPosition(Projection.Get(),Player);
        for(int32 I=0;I<Points.Num();++I)if(auto* T=Points[I].Terminal.Get()){
            Points[I].UV=UFGMapFunctionLibrary::GetNormalizedPosition(Projection.Get(),T->GetActorLocation());
            if(Points[I].Selected)Selected=I;
        }
    }
    Regroup();
}
void SFWAtlas::ResetView(){Center=V(.5,.5);Zoom=1.;Regroup();}
void SFWAtlas::CenterOn(Ref Target)
{
    for(const auto& P:Points)if(P.Terminal==Target){
        Center=P.UV;Zoom=FMath::Max(Zoom,6.);Clamp();break;
    }
}
void SFWAtlas::Clamp()
{
    const double Half=.5/Zoom;
    Center.X=FMath::Clamp(Center.X,Half,1.-Half);
    Center.Y=FMath::Clamp(Center.Y,Half,1.-Half);
    Regroup();
}
void SFWAtlas::Scale(double Factor,V Pivot)
{
    const double Was=Zoom;
    Zoom=FMath::Clamp(Zoom*Factor,1.,64.);
    Center+=(Pivot-V(.5,.5))*(1./Was-1./Zoom);
    Clamp();
}
void SFWAtlas::Regroup()
{
    Groups.Reset();
    Invalidate(EInvalidateWidgetReason::Paint);
    if(!HasMap())return;
    // Spatial buckets keep large worlds responsive. Never choose arbitrarily between co-located stations.
    TMultiMap<FIntPoint,int32> Cells;
    constexpr double Size=36.;
    for(int32 I=0;I<Points.Num();++I){
        const auto& P=Points[I];if(!P.Terminal.IsValid())continue;
        const V Q=Screen(P.UV);
        if(Q.X<0||Q.Y<0||Q.X>Side||Q.Y>Side)continue;
        const FIntPoint Cell(FMath::FloorToInt(Q.X/Size),FMath::FloorToInt(Q.Y/Size));
        int32 GroupIndex=INDEX_NONE;
        double Best=Size*Size;
        for(int A=-1;A<=1;++A)for(int B=-1;B<=1;++B)
            for(auto It=Cells.CreateConstKeyIterator(Cell+FIntPoint(A,B));It;++It){
                const double D=(Groups[It.Value()].Pos-Q).SizeSquared();
                if(D<Best){GroupIndex=It.Value();Best=D;}
            }
        if(GroupIndex==INDEX_NONE){
            GroupIndex=Groups.AddDefaulted();Cells.Add(Cell,GroupIndex);
            Groups[GroupIndex].Pos=Q;Groups[GroupIndex].Lead=I;
        }
        auto& G=Groups[GroupIndex];G.Pins.Add(I);
        if(P.Selected){G.Lead=I;G.Selected=true;}
    }
    SetCursor(Drag?EMouseCursor::GrabHandClosed:Hit(CursorAt)!=INDEX_NONE?EMouseCursor::Hand:EMouseCursor::GrabHand);
}
int32 SFWAtlas::Hit(V P)const
{
    int32 Found=INDEX_NONE;double Best=21.*21.;
    for(int32 I=0;I<Groups.Num();++I){
        const double D=(Groups[I].Pos-P).SizeSquared();
        if(D<Best){Found=I;Best=D;}
    }
    return Found;
}
FReply SFWAtlas::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
    PressedAt=CursorAt=G.AbsoluteToLocal(E.GetScreenSpacePosition());Before=Center;Drag=false;Down=true;
    return FReply::Handled().CaptureMouse(SharedThis(this));
}
FReply SFWAtlas::OnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    CursorAt=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    if(Down&&(Drag||(PressedAt-CursorAt).SizeSquared()>16.)){
        Drag=true;Center=Before+(PressedAt-CursorAt)/(Side*Zoom);Clamp();
    }else{
        SetCursor(Hit(CursorAt)==INDEX_NONE?EMouseCursor::GrabHand:EMouseCursor::Hand);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    return FReply::Handled();
}
FReply SFWAtlas::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E)
{
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
    CursorAt=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    const int32 Index=Hit(CursorAt);
    const bool Click=Down&&!Drag&&(PressedAt-CursorAt).SizeSquared()<=16.;
    Down=Drag=false;
    if(Click&&Index!=INDEX_NONE&&Pick){
        TArray<Ref> Targets;
        for(int32 I:Groups[Index].Pins)if(Points[I].Terminal.IsValid())Targets.Add(Points[I].Terminal);
        if(!Targets.IsEmpty())Pick(Targets);
    }
    SetCursor(Hit(CursorAt)==INDEX_NONE?EMouseCursor::GrabHand:EMouseCursor::Hand);
    return FReply::Handled().ReleaseMouseCapture();
}
FReply SFWAtlas::OnMouseWheel(const FGeometry& G,const FPointerEvent& E)
{
    CursorAt=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    if(!Down)Scale(FMath::Pow(1.45,double(E.GetWheelDelta())),CursorAt/Side);
    return FReply::Handled();
}
void SFWAtlas::OnMouseLeave(const FPointerEvent& E)
{
    SLeafWidget::OnMouseLeave(E);CursorAt=V(-80,-80);Invalidate(EInvalidateWidgetReason::Paint);
}
void SFWAtlas::OnMouseCaptureLost(const FCaptureLostEvent& E)
{
    SLeafWidget::OnMouseCaptureLost(E);Down=Drag=false;
}

int32 SFWAtlas::OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const
{
    using namespace FWStation;
    using C=FLinearColor;
    const auto A=ESlateDrawEffect::None;
    const auto* Fill=FCoreStyle::Get().GetBrush("WhiteBrush");
    static const FSlateRoundedBoxBrush Disc(C::White);
    static const FSlateRoundedBoxBrush Chip(C::White,5.f);
    const C Ink=Steel(0x0c141d),Gold=Steel(0xffa047),Ice=Steel(0x61d9ff),Mint=Steel(0x80e4b7);
    auto Rect=[&](V Point,V Size){return Geo.ToPaintGeometry(FVector2f(Size),FSlateLayoutTransform(FVector2f(Point)));};
    auto Block=[&](V Point,V Size,C Color,const FSlateBrush* Brush=nullptr){
        FSlateDrawElement::MakeBox(Out,Layer,Rect(Point,Size),Brush?Brush:Fill,A,Color);
    };
    auto Round=[&](V Point,double R,C Color){Block(Point-V(R,R),V(2.*R,2.*R),Color,&Disc);};
    auto Write=[&](V Point,const FString& Name,int32 Size,C Color,bool Bold=false){
        FSlateDrawElement::MakeText(Out,Layer,Rect(Point,{Side,55}),Name,Font(Size,Bold),A,Color);
    };
    auto Stroke=[&](V P,V Q,C Color,float Width=1.6f){
        TArray<FVector2f> Trace{FVector2f(P),FVector2f(Q)};
        FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Trace),A,Color,true,Width);
    };
    auto Path=[&](V Origin,std::initializer_list<V> Verts,C Color,float Width=2.f){
        TArray<FVector2f> Trace;
        for(V Q:Verts)Trace.Emplace(FVector2f(Origin+Q));
        FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Trace),A,Color,true,Width);
    };
    Out.PushClip(FSlateClippingZone(Geo));
    Block({0,0},{Side,Side},Ink);++Layer;
    if(!HasMap()){
        Write({48,315},Language(TEXT("地图暂时不可用，可从设备列表选择。"),TEXT("Map unavailable. Select a device from the list.")),16,Light);
        Out.PopClip();return Layer;
    }
    for(int I=0;I<4;++I){
        V Q=Screen({(I%2)*.5,(I/2)*.5});
        V Span=V(Side,Side)*(.5*Zoom);
        if(Q.X>Side||Q.Y>Side||(Q+Span).X<0||(Q+Span).Y<0)continue;
        FSlateDrawElement::MakeBox(Out,Layer,Rect(Q,Span),&Tiles[I],A,C::White);
    }
    ++Layer;Block({0,0},{Side,Side},Steel(0x0c2534,.20f));++Layer;
    for(int I=0;I<=8;++I){
        V Q=Screen({.125*I,.125*I});
        if(Q.X>=0&&Q.X<Side)Stroke({Q.X,0},{Q.X,Side},C(1,1,1,.12f),1.f);
        if(Q.Y>=0&&Q.Y<Side)Stroke({0,Q.Y},{Side,Q.Y},C(1,1,1,.12f),1.f);
    }
    ++Layer;
    // Only the active selection contributes routes. Dashed lines are channel peers, not confirmed deliveries.
    if(Points.IsValidIndex(Selected)){
        const auto& Sel=Points[Selected];
        for(const auto& P:Points)if(P.Linked){
            V From=Screen(Sel.Gun?Sel.UV:P.UV),To=Screen(Sel.Gun?P.UV:Sel.UV);
            const double Len=V::Distance(From,To);
            if(Len<34.)continue;
            const V Axis=(To-From)/Len,Normal(-Axis.Y,Axis.X);
            // Clip the parametric segment before drawing dashes so work is bounded at high zoom.
            double Lo=0,Hi=Len;
            auto Limit=[&](double X,double D){
                if(FMath::Abs(D)<1.e-7)return X>=-4.&&X<=Side+4.;
                double L=(-4.-X)/D,H=(Side+4.-X)/D;
                Lo=FMath::Max(Lo,FMath::Min(L,H));Hi=FMath::Min(Hi,FMath::Max(L,H));return Lo<Hi;
            };
            if(!Limit(From.X,Axis.X)||!Limit(From.Y,Axis.Y))continue;
            const auto Tone=P.Auto?Ice:Gold;
            Stroke(From+Axis*Lo,From+Axis*Hi,Steel(0x080e16,.72f),4.6f);
            ++Layer;
            if(P.Auto){
                for(double I=Lo;I<Hi;I+=16.)Stroke(From+Axis*I,From+Axis*FMath::Min(I+9.,Hi),Tone,2.3f);
            }else Stroke(From+Axis*Lo,From+Axis*Hi,Tone,2.5f);
            if(Hi-Lo>55.){
                V Head=From+Axis*(Lo+(Hi-Lo)*.58);
                Path(Head,{Normal*6.-Axis*8.,V(0,0),-Normal*6.-Axis*8.},Ink,6.f);
                ++Layer;
                Path(Head,{Normal*6.-Axis*8.,V(0,0),-Normal*6.-Axis*8.},Tone,2.8f);
            }
        }
    }
    ++Layer;
    V Here=Screen(PlayerUV);
    if(Here.X>=0&&Here.Y>=0&&Here.X<=Side&&Here.Y<=Side){
        const bool UnderPin=Hit(Here)!=INDEX_NONE;
        Round(Here,UnderPin?26.:9.,Ink);++Layer;Round(Here,UnderPin?24.:6.,White);
        if(UnderPin){++Layer;Round(Here,21.5,Ink);}
    }
    const int32 Hovered=Drag?INDEX_NONE:Hit(CursorAt);
    ++Layer;
    for(int32 I=0;I<Groups.Num();++I){
        const auto& G=Groups[I];const V P=G.Pos;
        if(G.Selected||I==Hovered)Round(P,22,Steel(0x101821,.86f));
        else Round(P,17,Ink);
    }
    ++Layer;
    for(int32 I=0;I<Groups.Num();++I){
        const auto& G=Groups[I];V P=G.Pos;
        if(G.Selected||I==Hovered)Round(P,19.5,I==Hovered?White:Gold);
    }
    ++Layer;
    for(const auto& G:Groups)Round(G.Pos,17,Ink);
    ++Layer;
    for(const auto& G:Groups){
        const auto& P=Points[G.Lead];
        Round(G.Pos,14,G.Pins.Num()>1?White:P.Hazard?Rose:P.Gun?Gold:P.Pipe?Ice:Mint);
    }
    ++Layer;
    for(const auto& G:Groups){
        const auto& P=Points[G.Lead];V O=G.Pos;
        if(G.Pins.Num()>1){
            FString Count=G.Pins.Num()>99?TEXT("99+"):FString::FromInt(G.Pins.Num());
            Write(O+V(-4.35*Count.Len(),-9.),Count,11,Ink,true);
        }else if(P.Gun){
            Path(O,{{-8,7},{8,7}},Ink,2.);
            Path(O,{{-6,5},{-3,-2},{2,-2},{6,5},{-6,5}},Ink,2.);
            Path(O,{{-5,-2},{5,-8},{8,-4},{3,-2},{2,-3},{0,-1}},Ink,2.);
        }else if(P.Pipe){
            Path(O,{{0,-8},{6,1},{6,5},{3,8},{-3,8},{-6,5},{-6,1},{0,-8}},Ink,2.);
            Stroke(O+V(-3,2),O+V(-2,5),Ink,1.5f);
        }else{
            Path(O,{{-7,-4},{0,-8},{7,-4},{7,4},{0,8},{-7,4},{-7,-4},{0,0},{7,-4}},Ink,1.9f);
            Stroke(O,O+V(0,8),Ink,1.9f);
        }
        if(P.Offline&&G.Pins.Num()==1)Round(O+V(12,-12),6.,Ink);
    }
    ++Layer;
    for(const auto& G:Groups)if(Points[G.Lead].Offline&&G.Pins.Num()==1)Round(G.Pos+V(12,-12),4.,Rose);
    ++Layer;
    Block({13,13},{114,34},Steel(0x111a23,.91f),&Chip);
    ++Layer;
    Path({33,30},{{-6,7},{0,-8},{6,7},{0,3},{-6,7}},White,1.8f);
    Write({47,20},FString::Printf(TEXT("N    %.1f×"),Zoom),12,White,true);
    // Give the selected station and its neighbours names when they fit.
    // Reserve marker and label rectangles so a factory district stays clickable.
    auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    TArray<FBox2D> Occupied;
    Occupied.Emplace(V(10,10),V(131,51));
    Occupied.Emplace(Here-V(12,12),Here+V(12,12));
    for(const auto& G:Groups)Occupied.Emplace(G.Pos-V(23,23),G.Pos+V(23,23));
    int32 Labels=0;
    for(int32 Pass=0;Pass<=2;++Pass)for(int32 I=0;I<Groups.Num();++I){
        const auto& G=Groups[I];
        const auto& P=Points[G.Lead];
        const bool Hover=I==Hovered,Cluster=G.Pins.Num()>1&&Hover;
        if(Pass==0&&(!G.Selected||Hover))continue;
        if(Pass==1&&(G.Selected||Hover||G.Pins.Num()>1||!P.Linked||Labels>=12))continue;
        if(Pass==2&&!Hover)continue;
        FString Name=Cluster?(PanelChinese()?FString::Printf(TEXT("此处有 %d 台设备"),G.Pins.Num()):FString::Printf(TEXT("%d devices here"),G.Pins.Num())):P.Title;
        const FString Sub=Cluster?Language(TEXT("点击查看列表"),TEXT("Click to choose a device")):P.Detail;
        const int Size=Hover||G.Selected?12:11;
        const auto LabelFont=Font(Size,true);
        const double MaxName=Hover?300.:G.Selected?225.:155.;
        auto TextWidth=[&](const FString& S){return double(Measure->Measure(FStringView(S),LabelFont).X);};
        if(TextWidth(Name)>MaxName){
            int32 L=1,H=Name.Len();
            while(L+1<H){int32 Mid=(L+H)/2;if(TextWidth(Name.Left(Mid)+TEXT("…"))<MaxName)L=Mid;else H=Mid;}
            Name=Name.Left(L)+TEXT("…");
        }
        const double Width=FMath::Max(TextWidth(Name)+24.,Hover?FMath::Max(182.,double(Measure->Measure(FStringView(Sub),Font(11)).X)+23.):60.);
        const double Height=Hover?58.:G.Selected?32.:27.;
        const double CenterX=FMath::Clamp(G.Pos.X-Width*.5,6.,Side-Width-6.);
        bool Placed=false;
        V Base;
        const bool Below=!G.Selected&&G.Pos.Y>Side*.5;
        const double Gap=G.Selected?28.:24.;
        for(int32 Try=0;Try<4;++Try){
            if(Try<2)Base=V(CenterX,(Below!=(Try==1))?G.Pos.Y+Gap:G.Pos.Y-Height-Gap);
            else Base=V(Try==2?G.Pos.X+Gap:G.Pos.X-Width-Gap,G.Pos.Y-Height*.5);
            if(Base.X<4||Base.Y<4||Base.X+Width>Side-4||Base.Y+Height>Side-4)continue;
            const FBox2D Area(Base,Base+V(Width,Height));
            if(!Hover&&Occupied.ContainsByPredicate([&](const FBox2D& B){return B.Intersect(Area);}))continue;
            Placed=true;Occupied.Emplace(Base-V(3,3),Base+V(Width+3,Height+3));break;
        }
        if(!Placed)continue;
        ++Labels;
        ++Layer;Block(Base,V(Width,Height),Steel(0x0f1822,G.Selected||Hover?.96f:.85f),&Chip);
        ++Layer;Block(Base+V(0,4),V(3,Height-8),G.Selected?Gold:P.Gun?Gold:P.Pipe?Ice:Mint);
        Out.PushClip(FSlateClippingZone(Rect(Base,V(Width-4,Height))));
        ++Layer;Write(Base+V(11,Size==12?6.:4.),Name,Size,White,true);
        if(Hover)Write(Base+V(10,31),Sub,11,Light);
        Out.PopClip();
    }
    Out.PopClip();return Layer;
}
