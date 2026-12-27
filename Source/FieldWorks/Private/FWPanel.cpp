#include "FWTerminal.h"
#include "FWNetwork.h"
#include "FWTransfer.h"
#include "FWAtlas.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Framework/Application/SlateApplication.h"

using namespace FWStation;
#define FWT(Z,E) FWStation::Language(TEXT(Z),TEXT(E))

class SFWPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFWPanel){}
        SLATE_ARGUMENT(AFWTerminal*,Station)
        SLATE_ARGUMENT(AFGCharacterPlayer*,Operator)
    SLATE_END_ARGS()
    TWeakObjectPtr<AFWTerminal> Station;
    TWeakObjectPtr<AFGCharacterPlayer> Pilot;
    bool bCursor=false;
    void Changed(){if(!bMap)bRefreshHeader=true;NextBook=0.;}
    void DispatchResult(AFWTerminal* Subject,EFWOrder Action,bool Success){
        if(!bMap||!Subject||Station.Get()!=Subject)return;
        if(Success)Notice(FWT("设置已保存","Settings saved"),1.35);
        else if(Action==EFWOrder::Filter)Notice(FWT("请检查材料类型、管道和在途货物。","Check the material type, pipe contents and incoming cargo."));
        else Notice(FWT("设置未生效，请检查设备状态和操作距离。","Change rejected. Check the device and your distance to the console."));
        NextBook=Next=0.;
    }
    void Result(EFWOrder Action,bool Success){
        if(bMap)return;
        if(!Success){
            if(Action==EFWOrder::Filter)Notice(FWT("储罐、在途货物或管道中仍有另一种介质。","Another fluid remains in storage, in transit or in a pipe."));
            else if(Action==EFWOrder::Load)Notice(FWT("请检查背包和炮台的剩余空间。","Check your inventory and the free slots."));
            else if(Action==EFWOrder::TakeCube || Action==EFWOrder::TakeStock)Notice(FWT("背包已满，或货物已离开原位。","Inventory full or cargo already moved."));
            else Notice(FWT("操作未生效，请检查距离和设备当前状态。","No change. Check your distance and current machine state."));
        }else{
            if(Action==EFWOrder::Load)Notice(FWT("已从背包装入一包。","Cube loaded from inventory."),1.8);
            if(Action==EFWOrder::TakeCube || Action==EFWOrder::TakeStock)Notice(FWT("已取回到背包。","Moved to inventory."),1.8);
            if(Action==EFWOrder::Drain)Notice(FWT("本机余量已排空。","Local tank drained."));
            if(Action==EFWOrder::Filter)HintUntil=0.;
        }
        NextBook=0.;
    }
    void Construct(const FArguments& Args)
    {
        Access=Station=Args._Station;Pilot=Args._Operator;Rebuild();
    }
    bool SupportsKeyboardFocus()const override{return true;}
    FReply OnPreviewKeyDown(const FGeometry& Geo,const FKeyEvent& E)override
    {
        if(E.GetKey()==EKeys::Escape)
        {
            if(bEdit){bEdit=false;Rebuild();}
            else if(bBag || bFlights){bBag=bFlights=false;Rebuild();}
            else if(bMap)ExitMap();
            else Close();
            return FReply::Handled();
        }
        return SCompoundWidget::OnPreviewKeyDown(Geo,E);
    }
    void Tick(const FGeometry& Geo,const double Now,const float Dt)override
    {
        SCompoundWidget::Tick(Geo,Now,Dt);
        if(!Access.IsValid()||Access->GetIsDismantled()||!Pilot.IsValid()||!Pilot->IsLocallyControlled()){Close();return;}
        if(bFocus && NameField)
        {
            bFocus=false;FSlateApplication::Get().SetKeyboardFocus(NameField,EFocusCause::SetDirectly);
        }
        if(bRefreshHeader && !bEdit && !(ChannelField && ChannelField->HasAnyUserFocusOrFocusedDescendants())){Rebuild();return;}
        if(Now>=Next)
        {
            Next=Now+(bMap?.28:.15);
            if(FVector::DistSquared(Pilot->GetActorLocation(),Access->GetActorLocation())>FMath::Square(3800.) ||
                (bMap&&(Pilot->IsDrivingVehicle() || !Pilot->GetHealthComponent() || Pilot->GetHealthComponent()->IsDead()))){Close();return;}
            Refresh();
        }
    }
private:
    using LabelPtr=TSharedPtr<STextBlock>;
    using Host=TSharedPtr<SBox>;
    double Next=0.,HintUntil=0.,PurgeUntil=0.,NextBook=0.;
    bool bBag=false,bFlights=false,bEdit=false,bFocus=false;
    Kind PurgeKind;
    int32 PurgeLitres=0;
    FTransfer Selected;
    FString Query,GridKey,SmallKey,Hint;
    // Shared by the status line, tile keys and tooltips of a single refresh.
    TMap<Kind,EFWGate> RouteCache;
    EFWGate GateFor(AFWTerminal* T,Kind Raw)
    {
        if(const auto* Found=RouteCache.Find(Raw))return *Found;
        return RouteCache.Add(Raw,T->RouteFor(Raw));
    }
    struct MaterialRow{Kind Id;FString Name,Key;};
    TArray<MaterialRow> MaterialNames;
    static View TagView(View W,const TCHAR* Key){W->SetTag(FName(Key));return W;}
    TSharedPtr<SEditableTextBox> NameField,ChannelField;
    TSharedPtr<SScrollBox> Book;
    Host Grid,ReserveInfo,Badge;
    LabelPtr State,Power,Message,StockInfo,Detail,PageInfo,PageTitle,Velocity,TargetSummary,ShotTime;
    LabelPtr Track[2],Percent[2],Batch[2],Record[4];
    TSharedPtr<SLevelBar> Bars[2];
    TArray<FString> RowText;
    TArray<Host> Rows;
    void Close(){if(auto* T=Access.Get())T->ClosePanel();}
    bool Configure(EFWOrder Action,int32 Value=0,Kind Item=nullptr,AFWTerminal* Destination=nullptr,const FString& Name=FString())
    {
        auto* T=Station.Get();auto* Origin=Access.Get();
        if(!T||!Origin||!Pilot.IsValid())return false;
        return bMap?Origin->SendDispatch(Pilot.Get(),T,Action,Value,Item,Destination,Name):
                    T->Request(Pilot.Get(),Action,Value,Item,Destination,Name);
    }
    static FString Heading(const AFWTerminal* T)
    {
        if(T->Launcher())return FWT("物流电磁炮","Cargo Launcher");
        if(T->Packer())return T->Fluid()?FWT("流体打包站","Fluid Packer"):FWT("固体打包站","Solid Packer");
        return T->Fluid()?FWT("流体接收站","Fluid Receiver"):FWT("固体接收站","Solid Receiver");
    }
    static FString TitleOf(const AFWTerminal* T)
    {
        if(!T)return FWT("接收站已拆除","Receiver removed");
        if(!T->StationName.IsEmpty())return T->StationName;
        return Heading(T)+FString::Printf(TEXT(" #%02d"),T->StationNumber);
    }
    static FString Range(double Meters)
    {
        return Meters<1000.?FString::Printf(TEXT("%.0f m"),Meters):FString::Printf(TEXT("%.1f km"),Meters*.001);
    }
    static FString Units(int64 Amount,bool Pipe)
    {
        if(Pipe)
        {
            if(Amount%1000)return FString::Printf(TEXT("%.3f m³"),Amount*.001);
            return FText::AsNumber(Amount/1000).ToString()+TEXT(" m³");
        }
        return FText::AsNumber(Amount).ToString()+FWT(" 件"," items");
    }
    static FString PerCube(bool Pipe,int64 Packs=1)
    {
        return Units(Packs*(Pipe?FWPlan::FluidBatch:FWPlan::SolidBatch),Pipe);
    }
    static FString ByBox(int N)
    {
        return FString::FromInt(N)+(PanelChinese()?TEXT(" 包"):(N==1?TEXT(" cube"):TEXT(" cubes")));
    }
    static FString Inventory(int32 Count,bool Pipe)
    {
        return Pipe?Units(Count,true):FString::FromInt(Count);
    }
    static FString PairUnits(int64 Solid,int64 Fluid)
    {
        if(!Fluid && !Solid)return FWT("暂无记录","No events yet");
        if(!Solid)return PerCube(true,Fluid);
        if(!Fluid)return PerCube(false,Solid);
        return PerCube(false,Solid)+TEXT("    /    ")+PerCube(true,Fluid);
    }
    static void Put(const LabelPtr& Label,const FString& Value,FLinearColor Ink=White)
    {
        if(!Label)return;
        if(Label->GetText().ToString()!=Value)Label->SetText(Txt(Value));
        Label->SetColorAndOpacity(Ink);
    }
    static View Help(View Item,const FString& Tip)
    {
        Item->SetToolTipText(Txt(Tip));return Item;
    }
    void Notice(const FString& Info,double Seconds=3.4)
    {
        Hint=Info;HintUntil=FPlatformTime::Seconds()+Seconds;
        if(Message)Put(Message,Hint,Orange);
    }
    void Reselect()
    {
        bBag=bFlights=false;
        Query.Reset();Selected=FTransfer();HintUntil=PurgeUntil=0.;Rebuild();
    }
    void Mode(bool Space)
    {
        auto* T=Station.Get();if(!T || !T->Launcher() || T->bDeepSpace==Space)return;
        if(T->Request(Pilot.Get(),EFWOrder::Space,Space))Reselect();
    }
    void Policy(bool Auto)
    {
        auto* T=Station.Get();if(!T || Auto==T->bNetworked)return;
        if(Configure(EFWOrder::Policy,Auto))Reselect();
    }
    void Pause()
    {
        auto* T=Station.Get();if(!T)return;
        Configure(EFWOrder::Pause,!T->bStop);
        bEdit=false;PurgeUntil=HintUntil=0.;
        Rebuild();
    }
    void Purge()
    {
        auto* T=Station.Get();if(!T)return;
        FScopeLock Guard(&T->Lock);
        if(T->Incoming || T->Sealing || T->Litres<=0 || T->Litres>=FWPlan::FluidBatch)
        {PurgeUntil=0.;Notice(FWT("仅可排空不足 25 m³ 的尾料，请先等装填和收货完成。","Only an idle remainder below 25 m³ can be drained."));return;}
        if(FPlatformTime::Seconds()<=PurgeUntil && PurgeKind==T->Liquid && T->Litres<=PurgeLitres)
        {
            PurgeUntil=0.;T->Request(Pilot.Get(),EFWOrder::Drain,PurgeLitres,PurgeKind);
            Refresh();return;
        }
        PurgeKind=T->Liquid;PurgeLitres=T->Litres;PurgeUntil=FPlatformTime::Seconds()+5.;
        Notice(FWT("5 秒内再按一次排空本机余量  ","Repeat within 5 s to drain  ")+Units(PurgeLitres,true),5.);
    }
    View Header(AFWTerminal* T)
    {
        auto Top=SNew(SHorizontalBox);
        const auto Icon=T->Launcher()?Symbol::Cannon:T->Packer()?Symbol::Cargo:Symbol::Inbound;
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,13,0)[Mark(Icon,31,Light)];
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center)[Text(Heading(T),21,White,true)];
        NameField.Reset();
        if(bEdit)
        {
            Top->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0,16,0)[High(39,
              SAssignNew(NameField,SEditableTextBox).Tag(TEXT("FWName")).Style(EditStyle()).Font(Font(16)).SelectAllTextWhenFocused(true)
              .Text(Txt(T->StationName)).HintText(Txt(FWT("输入站名，回车保存","Enter a name and press Enter")))
              .OnTextCommitted_Lambda([this](const FText& V,ETextCommit::Type Why){
                if(!bEdit)return;
                if(auto* S=Station.Get();S && Why!=ETextCommit::OnCleared)S->Request(Pilot.Get(),EFWOrder::Rename,0,nullptr,nullptr,V.ToString().TrimStartAndEnd().Left(42));
                bEdit=false;
                if(Why==ETextCommit::OnEnter)Rebuild();
                else bRefreshHeader=true;
              }))];
            bFocus=true;
        }
        else
        {
            auto Edit=[this]{bEdit=true;Rebuild();};
            const FString Name=T->StationName.IsEmpty()?FString::Printf(TEXT("#%02d"),T->StationNumber):T->StationName;
            auto NameLine=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                  [SNew(SBox).MaxDesiredWidth(450)[Text(Name,20,White,true)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(11,0,0,0)[Mark(Symbol::Edit,20,Muted)];
            Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,0,0)
                [Help(High(41,Press(NameLine,Edit,KeyTone::Flat,FMargin(7,0))),FWT("重命名","Rename"))];
            Top->AddSlot().FillWidth(1)[SNullWidget::NullWidget];
        }
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,11,0)[Fixed(158,38,TagView(
            KeyLabel(FWT("全图调度","Dispatch map"),Symbol::Link,[this]{EnterMap();},KeyTone::Check,14,Orange),TEXT("FWDispatch")))];
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Fixed(100,36,KeyText(PanelChinese()?TEXT("English"):TEXT("中文"),[this]{
            PanelChinese()=!PanelChinese();
            if(GConfig)GConfig->SetBool(TEXT("FieldWorks"),TEXT("ChinesePanel"),PanelChinese(),GGameUserSettingsIni);
            Query.Reset();HintUntil=0.;Rebuild();
        },KeyTone::Tab,13,Light))];
        Top->AddSlot().AutoWidth().VAlign(VAlign_Center)[Help(Fixed(39,38,
            KeyIcon(Symbol::Close,[this]{Close();},KeyTone::Low,21,Light)),FWT("关闭  Esc","Close  Esc"))];
        return Box(Steel(0x20262d),Top,FMargin(22,0,17,0));
    }
    bool bRefreshHeader=false;
    View Tabs(AFWTerminal* T)
    {
        if(T->Launcher())
        {
            const bool Space=T->bDeepSpace;
            auto Delivery=Middle(SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Dot(Space?Muted:Dark,12)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("物流模式","Logistics"),17,Space?Light:Dark,true)]);
            return Middle(Fixed(520,46,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Press(Delivery,[this]{Mode(false);},Space?KeyTone::Tab:KeyTone::Active)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(3,0,0,0)
                 [Help(Press(Middle(SNew(SHorizontalBox)
                   +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Mark(Symbol::Alert,23,Space?White:Rose)]
                   +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("抛射模式","Ejection"),17,Space?White:Light,true)]),
                    [this]{Mode(true);},Space?KeyTone::Hazard:KeyTone::Tab),
                    FWT("切换后，待发和新送入的所有货物都会发往深空，点火后永久消失。","Eject all queued and incoming cubes. Fired cargo is lost permanently."))]));
        }
        if(T->Receiver())
            return Middle(Fixed(520,46,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[KeyLabel(FWT("指定接收","Direct intake"),Symbol::Inbound,[this]{Policy(false);},T->bNetworked?KeyTone::Tab:KeyTone::Active,16)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(3,0,0,0)[KeyLabel(FWT("频道补货","Channel requests"),Symbol::Link,[this]{Policy(true);},T->bNetworked?KeyTone::Active:KeyTone::Tab,16)]));
        return Middle(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(T->Fluid()?Symbol::Water:Symbol::Inbound,24,Light)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,24,0)[Text(PerCube(T->Fluid()),17,White,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Arrow,26,Aqua)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24,0,9,0)[Mark(Symbol::Cargo,25,Orange)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("1 个力场包","1 field cube"),17,White,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24,0,11,0)[Mark(Symbol::Clock,20,Muted)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("2 秒封装","2 s cycle"),14,Muted)]);
    }

    View ModeBar(AFWTerminal* T)
    {
        if(T->Packer() || T->bDeepSpace || bBag || bFlights)return Tabs(T);
        // Keep the channel editable BEFORE joining. Changing a preset here
        // never starts automatic supply or changes any direct routes.
        return SNew(SOverlay)
           +SOverlay::Slot()[Tabs(T)]
           +SOverlay::Slot().VAlign(VAlign_Center).HAlign(HAlign_Right).Padding(18,0)[ChannelEditor(T)];
    }
    View Card(View Title,View Inside,FLinearColor Stroke=Edge)
    {
        return Frame(DeckColor,SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[High(51,Box(PanelTop,Title,FMargin(19,6)))]
            +SVerticalBox::Slot().AutoHeight()[Rule(Stroke)]
            +SVerticalBox::Slot().FillHeight(1)[Box(DeckColor,Inside,FMargin(19,13,19,15))],FMargin(0),Stroke);
    }
    View Footer(AFWTerminal* T)
    {
        Power=Text(TEXT(""),16,White,true);State=Text(TEXT(""),16,Leaf,true);
        const bool Paused=T->bStop;
        auto Knob=SNew(SHorizontalBox);
        if(!Paused)Knob->AddSlot().FillWidth(1)[SNullWidget::NullWidget];
        Knob->AddSlot().AutoWidth().VAlign(VAlign_Center)[Fixed(24,22,Box(Paused?Muted:Leaf,SNullWidget::NullWidget,FMargin(0),true))];
        if(Paused)Knob->AddSlot().FillWidth(1)[SNullWidget::NullWidget];
        const auto Label=Paused?FWT("恢复","Resume"):T->Packer()?FWT("暂停打包","Pause packing"):
            T->Receiver()?FWT("暂停接收","Pause intake"):T->bDeepSpace?FWT("暂停抛射","Pause ejection"):FWT("暂停派送","Pause dispatch");
        auto Toggle=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,12,0)[Text(Label,14,Paused?Orange:White,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
             [Fixed(57,30,Frame(Paused?Well:Steel(0x57412d),Knob,FMargin(3),Paused?Edge:Orange))];
        auto Row=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Mark(Symbol::Power,21,Muted)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,11,0)[Text(FWT("额定功率","Rated power"),14,Muted)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Power.ToSharedRef()]]
            +SHorizontalBox::Slot().FillWidth(1.6f).VAlign(VAlign_Center).HAlign(HAlign_Center)
             [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[SAssignNew(Badge,SBox)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Text(FWT("运行状态","Status"),14,Muted)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[State.ToSharedRef()]]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)
              [Help(High(42,Press(Toggle,[this]{Pause();},KeyTone::Flat,FMargin(8,1))),
                 FWT("暂停本机进料和新任务，仍保持供电。","Pause intake and new jobs. Power stays connected."))];
        return Box(Steel(0x20262d),Row,FMargin(23,5,16,5));
    }
    void Rebuild()
    {
        if(bMap){BuildInspector();return;}
        auto* T=Station.Get();if(!T)return;
        FScopeLock Guard(&T->Lock);
        bRefreshHeader=false;PrevBadge=FLinearColor::Transparent;
        Book.Reset();Grid.Reset();ChannelField.Reset();MaterialNames.Reset();GridKey.Reset();SmallKey.Reset();
        Rows.Reset();RowText.Reset();NextBook=0.;
        Velocity.Reset();ShotTime.Reset();Detail.Reset();PageTitle.Reset();PageInfo.Reset();TargetSummary.Reset();ReserveInfo.Reset();
        for(auto& V:Track)V.Reset();for(auto& V:Percent)V.Reset();for(auto& V:Batch)V.Reset();
        for(auto& V:Bars)V.Reset();for(auto& V:Record)V.Reset();
        const auto PanelEdge=T->bDeepSpace?Steel(0xa34a51):Edge;
        auto Main=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,9,0)[Storage(T)]
            +SHorizontalBox::Slot().FillWidth(1.04f).Padding(9,0,0,0)[Controls(T)];
        Message=Text(TEXT(""),13,Muted);
        auto Page=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[High(61,Header(T))]
            +SVerticalBox::Slot().AutoHeight()[Rule(Edge)]
            +SVerticalBox::Slot().AutoHeight()[High(79,ModeBar(T))]
            +SVerticalBox::Slot().FillHeight(1).Padding(18,0)[Main]
            +SVerticalBox::Slot().AutoHeight().Padding(22,0)[High(37,SNew(SBox).VAlign(VAlign_Center)[Message.ToSharedRef()])]
            +SVerticalBox::Slot().AutoHeight()[Rule(Edge)]
            +SVerticalBox::Slot().AutoHeight()[High(59,Footer(T))];
        ChildSlot[Box(Steel(0x080d12,.52f),SNew(SScaleBox)
            .Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::Both)
            [Fixed(1220,764,Frame(Back,Page,FMargin(0),PanelEdge,2))],FMargin(34,54))];
        Refresh();
    }
    #include "FWPanelCargo.inl"
    #include "FWPanelRoutes.inl"
    #include "FWPanelReadings.inl"
    #include "FWPanelMap.inl"
};
#undef FWT
void AFWTerminal::ReportDispatch(AFWTerminal* Subject,EFWOrder Action,bool bSuccess)
{
    if(Panel)Panel->DispatchResult(Subject,Action,bSuccess);
}
void AFWTerminal::ReportOrder(EFWOrder Action,bool bSuccess)
{
    if(Panel)Panel->Result(Action,bSuccess);
}
void AFWTerminal::DirtyPanel()
{
    if(Panel)Panel->Changed();
}
void AFWTerminal::OpenPanel(AFGCharacterPlayer* Player)
{
    if(Panel || !GetWorld() || !Player || !Player->IsLocallyControlled() || !FSlateApplication::IsInitialized())return;
    auto* Viewport=GetWorld()->GetGameViewport();auto* PC=Cast<APlayerController>(Player->GetController());
    if(!Viewport || !PC)return;
    SAssignNew(Panel,SFWPanel).Station(this).Operator(Player);
    Panel->bCursor=PC->bShowMouseCursor;
    Viewport->AddViewportWidgetContent(Panel.ToSharedRef(),9000);
    PC->bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);Mode.SetWidgetToFocus(Panel);PC->SetInputMode(Mode);
}
void AFWTerminal::ClosePanel()
{
    if(!Panel)return;
    auto Old=Panel;Panel.Reset();
    if(GetWorld())if(auto* Viewport=GetWorld()->GetGameViewport())Viewport->RemoveViewportWidgetContent(Old.ToSharedRef());
    if(Old->Pilot.IsValid())if(auto* PC=Cast<APlayerController>(Old->Pilot->GetController()))
    {PC->bShowMouseCursor=Old->bCursor;PC->SetInputMode(FInputModeGameOnly());}
}
