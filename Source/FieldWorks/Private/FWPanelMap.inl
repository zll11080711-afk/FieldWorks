// Part of SFWPanel. Access is fixed for the lifetime of the physical panel.
// Station is only the subject of the inspector. A click selects; it never changes a route.
    using Ref=SFWAtlas::Ref;
    Ref Access;
    bool bMap=false,bDirectory=false;
    TSharedPtr<SFWAtlas> Atlas;
    Host Inspector;
    LabelPtr MapTotals,MapStatus,MapMetric,MapHelp;
    FString InspectorKey;
    TArray<Ref> Region;
    TSet<Ref> RegionSet;
    static bool CanInspect(const AFWTerminal* T)
    {
        return IsValid(T)&&T->bReady&&!T->GetIsDismantled()&&!T->IsActorBeingDestroyed()&&(T->Launcher()||T->Receiver());
    }
    static Symbol DeviceIcon(const AFWTerminal* T){return T->Launcher()?Symbol::Cannon:T->Fluid()?Symbol::Water:Symbol::Cargo;}
    static FLinearColor DeviceInk(const AFWTerminal* T){return T->Launcher()?Orange:T->Fluid()?Aqua:Leaf;}
    static FString ShortCode(const AFWTerminal* T){return FString::Printf(TEXT("%s-%02d"),*T->Code(),T->StationNumber);}
    static FString Preset(const AFWTerminal* T)
    {
        if(T->bDeepSpace)return FWT("抛射模式","Ejection");
        if(T->bNetworked)return FWT("频道 ","Channel ")+FString::FromInt(T->Channel);
        return T->Launcher()?FWT("指定站点","Direct"):FWT("指定接收","Direct");
    }
    FString DistanceTo(const AFWTerminal* T)const
    {
        return Pilot.IsValid()?Range(FVector::Distance(Pilot->GetActorLocation(),T->GetActorLocation())*.01):FString();
    }
    FString SettingsKey(AFWTerminal* T)const
    {
        return FString::Printf(TEXT("%d,%d,%d,%d,%d,%d#%s"),T->StationNumber,T->Channel,int(T->bNetworked),int(T->bStop),
            int(T->bPairs),int(T->bDeepSpace),*T->StationName);
    }
    void ClearSelectionState()
    {
        bBag=bFlights=bEdit=bFocus=bRefreshHeader=false;
        HintUntil=PurgeUntil=NextBook=Next=0.;Query.Reset();Selected=FTransfer();NameField.Reset();
    }
    void ResetBook()
    {
        Book.Reset();Grid.Reset();ChannelField.Reset();MaterialNames.Reset();GridKey.Reset();SmallKey.Reset();
        Rows.Reset();RowText.Reset();NextBook=0.;RouteCache.Reset();
        Velocity.Reset();ShotTime.Reset();Detail.Reset();PageTitle.Reset();PageInfo.Reset();TargetSummary.Reset();ReserveInfo.Reset();
        for(auto& V:Record)V.Reset();
        MapStatus.Reset();MapMetric.Reset();InspectorKey.Reset();
    }
    void Choose(Ref Target,bool Center=false)
    {
        if(!bMap||!CanInspect(Target.Get()))return;
        ClearSelectionState();
        Station=Target;bDirectory=false;Region.Reset();RegionSet.Reset();
        BuildInspector();RefreshMap();
        if(Center&&Atlas)Atlas->CenterOn(Target);
    }
    void Directory(const TArray<Ref>& Group={})
    {
        if(!bMap)return;
        ClearSelectionState();
        Station.Reset();bDirectory=true;
        Region=Group;RegionSet.Reset();for(const auto& R:Region)RegionSet.Add(R);
        BuildInspector();RefreshMap();
    }
    void ExitMap()
    {
        ClearSelectionState();bMap=bDirectory=false;Station=Access;
        if(Atlas)Atlas->Pick=nullptr;
        Inspector.Reset();Atlas.Reset();Region.Reset();RegionSet.Reset();MapTotals.Reset();MapHelp.Reset();
        ResetBook();Rebuild();
    }
    void EnterMap()
    {
        if(bMap||!Access.IsValid()||!Pilot.IsValid())return;
        ClearSelectionState();bMap=true;
        SAssignNew(Atlas,SFWAtlas,Access->GetWorld()).Tag(TEXT("FWAtlas"));
        Atlas->Pick=[this](const TArray<Ref>& Hit){
            if(Hit.Num()==1)Choose(Hit[0]);else Directory(Hit);
        };
        MapTotals=Text(TEXT(""),14,Light,true);MapHelp=Text(TEXT(""),12,Light);
        Message=Text(TEXT(""),13,Light);
        auto Top=SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Mark(Symbol::Link,30,Orange)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("全图调度","Dispatch map"),21,White,true)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(25,0,17,0)[Fixed(1,27,Box(Edge,SNullWidget::NullWidget))]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[MapTotals.ToSharedRef()]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Fixed(155,38,TagView(
            KeyLabel(FWT("设备列表","Devices"),Symbol::List,[this]{Directory();},KeyTone::Check,14,Orange),TEXT("FWDevices")))]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Fixed(174,38,TagView(
            KeyLabel(FWT("返回本机","Local panel"),Symbol::Return,[this]{ExitMap();},KeyTone::Tab,14,Light),TEXT("FWLocal")))]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(39,38,TagView(KeyIcon(Symbol::Close,[this]{Close();},KeyTone::Low,21,Light),TEXT("FWMapClose")))];
        auto MapBar=SNew(SHorizontalBox);
        auto Legend=[&](Symbol Icon,FLinearColor Color,const FString& Title){
            MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)[Mark(Icon,20,Color)];
            MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,16,0)[Text(Title,12,Light,true)];
        };
        Legend(Symbol::Cannon,Orange,FWT("炮台","Launcher"));
        Legend(Symbol::Cargo,Leaf,FWT("固体站","Solid"));
        Legend(Symbol::Water,Aqua,FWT("流体站","Fluid"));
        MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,7,0)[Dot(Rose,9)];
        MapBar->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(FWT("停机","Inactive"),12,Light)];
        MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Fixed(36,32,TagView(KeyIcon(Symbol::Minus,[this]{Atlas->Scale(.5);},KeyTone::Base,17),TEXT("FWZoomOut")))];
        MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Fixed(88,32,TagView(KeyText(FWT("全图","Reset"),[this]{Atlas->ResetView();},KeyTone::Base,13),TEXT("FWResetMap")))];
        MapBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Fixed(36,32,TagView(KeyIcon(Symbol::Plus,[this]{Atlas->Scale(2.);},KeyTone::Base,17),TEXT("FWZoomIn")))];
        auto Left=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Fixed(704,704,Atlas.ToSharedRef())]
            +SVerticalBox::Slot().AutoHeight()[High(52,Box(PanelTop,MapBar,FMargin(16,0,9,0)))];
        auto Main=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Frame(Well,Left,FMargin(0),Edge)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(18,0,0,0)[SAssignNew(Inspector,SBox)];
        auto Bottom=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,16,0)[Mark(Symbol::Dial,20,Orange)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(670,23,MapHelp.ToSharedRef())]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(24,0,0,0)[Message.ToSharedRef()];
        auto Body=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[High(62,Box(Steel(0x202830),Top,FMargin(22,0,17,0)))]
            +SVerticalBox::Slot().AutoHeight()[Rule(Edge)]
            +SVerticalBox::Slot().AutoHeight().Padding(18,16,18,0)[High(758,Main)]
            +SVerticalBox::Slot().FillHeight(1)[Box(Back,Bottom,FMargin(22,0))];
        ChildSlot[Box(Steel(0x080d12,.68f),SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::Both)
            [Fixed(1380,892,Frame(Back,Body,FMargin(0),Edge,2))],FMargin(25,30))];
        if(CanInspect(Access.Get()))Choose(Access);else Directory();
    }
    View DeviceDirectory()
    {
        auto Title=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Region.IsEmpty()?FWT("全部设备","All devices"):FWT("此处的设备","Devices here"),18,White,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SAssignNew(PageInfo,STextBlock).Font(Font(13,true)).ColorAndOpacity(Light)];
        auto Body=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,14)[High(42,SearchBox(FWT("搜索名称、编号或频道","Find by name, ID or channel")))]
            +SVerticalBox::Slot().FillHeight(1)[SAssignNew(Book,SScrollBox)];
        return Card(Title,Body);
    }
    void ListDevices(UFWNetwork* Net)
    {
        if(!Book||!PageInfo||!Net)return;
        TArray<AFWTerminal*> List;
        for(auto W:Net->Members)if(auto* A=W.Get();CanInspect(A)&&(Region.IsEmpty()||RegionSet.Contains(W))){
            if(!Query.IsEmpty()&&!TitleOf(A).Contains(Query)&&!ShortCode(A).Contains(Query)&&!Preset(A).Contains(Query)&&!Heading(A).Contains(Query))continue;
            List.Add(A);
        }
        List.Sort([](const AFWTerminal& A,const AFWTerminal& B){
            return A.Type==B.Type?A.StationNumber<B.StationNumber:uint8(A.Type)<uint8(B.Type);
        });
        Put(PageInfo,PanelChinese()?FString::Printf(TEXT("%d 台"),List.Num()):FString::Printf(TEXT("%d devices"),List.Num()),Light);
        LineCount=0;
        for(auto* A:List){
            const Ref R=A;
            const bool Live=A->Running()&&!A->bStop;
            const FString Caption=ShortCode(A)+TEXT("    ·    ")+Preset(A)+TEXT("    ·    ")+DistanceTo(A);
            const FString Title=TitleOf(A);
            const FString Status=A->bStop?FWT("暂停","Paused"):Live?FWT("运行","Online"):FWT("离线","Offline");
            LineItem(FString::Printf(TEXT("%u|"),A->GetUniqueID())+Title+Caption+Status,[&]()->View{
                auto Row=SNew(SHorizontalBox)
                  +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,14,0)[Fixed(40,40,Middle(Mark(DeviceIcon(A),28,DeviceInk(A))))]
                  +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[Help(Text(Title,15,White,true),Title)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Text(Caption,12,Muted)]]
                  +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0)[Text(Status,12,Live?Leaf:Rose,true)]
                  +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Arrow,19,Muted)];
                auto Button=Press(High(57,Row),[this,R]{Choose(R,!Region.IsEmpty());},KeyTone::Low,FMargin(10,6));
                Button->SetTag(FName(*(TEXT("FWPick-")+ShortCode(A))));return Button;
            });
        }
        if(!LineCount)LineItem(TEXT("-"),[&]{return High(111,Middle(Text(Query.IsEmpty()?FWT("暂无设备，请先建造炮台或接收站","Build a launcher or receiver first"):FWT("没有匹配的设备","No matching devices"),14,Muted)));});
        while(Rows.Num()>LineCount){Book->RemoveSlot(Rows.Last().ToSharedRef());Rows.Pop();RowText.Pop();}
    }

    View DeviceHeading(AFWTerminal* T)
    {
        auto Title=SNew(SHorizontalBox);
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Mark(DeviceIcon(T),28,DeviceInk(T))];
        if(bEdit){
            Title->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,12,0)[High(40,
                SAssignNew(NameField,SEditableTextBox).Tag(TEXT("FWMapName")).Style(EditStyle()).Font(Font(15))
                .Text(Txt(T->StationName)).HintText(Txt(FWT("输入设备名，回车保存","Enter device name, then press Enter")))
                .SelectAllTextWhenFocused(true)
                .OnTextCommitted_Lambda([this,R=Station](const FText& Input,ETextCommit::Type Why){
                    if(!bMap||!bEdit||R!=Station||!R.IsValid())return;
                    bEdit=false;bFocus=false;
                    if(Why==ETextCommit::OnEnter)Configure(EFWOrder::Rename,0,nullptr,nullptr,Input.ToString().TrimStartAndEnd().Left(42));
                    bRefreshHeader=true;
                }))];
            bFocus=true;
        }else{
            auto Label=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(TitleOf(T),18,White,true)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0)[Mark(Symbol::Edit,18,Muted)];
            Title->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,10,0)[Help(High(42,TagView(
                Press(Label,[this]{bEdit=true;BuildInspector();},KeyTone::Flat,FMargin(5,0)),TEXT("FWMapRename"))),TitleOf(T)+FWT("   ·   重命名","   ·   Rename"))];
        }
        Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Fixed(92,36,TagView(KeyLabel(FWT("定位","Locate"),Symbol::Dial,
            [this]{if(Atlas)Atlas->CenterOn(Station);},KeyTone::Low,12,Light),TEXT("FWLocate")))];
        if(!(T->bDeepSpace&&T->bStop)){
            Title->AddSlot().AutoWidth().VAlign(VAlign_Center)[Fixed(104,36,TagView(KeyText(T->bStop?FWT("恢复","Resume"):FWT("暂停","Pause"),
               [this]{Pause();},T->bStop?KeyTone::Active:KeyTone::Low,13,T->bStop?Dark:Light),TEXT("FWMapPause")))];
        }
        MapStatus=Text(TEXT(""),13,Light,true);MapMetric=Text(TEXT(""),13,Light);
        auto Status=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,11,0)[Text(ShortCode(T),12,DeviceInk(T),true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Text(Heading(T)+TEXT("    ·    ")+DistanceTo(T),12,Muted)]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[MapStatus.ToSharedRef()];
        auto Settings=SNew(SHorizontalBox);
        if(T->bDeepSpace){
            Settings->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(FWT("抛射模式只能在炮台现场启用或恢复。","Visit this launcher to enable or resume ejection."),14,Rose,true)];
        }else{
            if(T->Receiver()){
                Settings->AddSlot().FillWidth(1).Padding(0,0,3,0)[TagView(KeyText(FWT("指定接收","Direct intake"),[this]{Policy(false);},T->bNetworked?KeyTone::Tab:KeyTone::Active,13,T->bNetworked?Light:Dark),TEXT("FWDirect"))];
                Settings->AddSlot().FillWidth(1).Padding(3,0,12,0)[TagView(KeyText(FWT("频道补货","Channel requests"),[this]{Policy(true);},T->bNetworked?KeyTone::Active:KeyTone::Tab,13,T->bNetworked?Dark:Light),TEXT("FWChannelMode"))];
            }else{
                Settings->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(Preset(T),15,Orange,true)];
            }
            Settings->AddSlot().AutoWidth().VAlign(VAlign_Center)[ChannelEditor(T)];
        }
        auto Content=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[High(44,Title)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,6)[High(22,Status)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)[MapMetric.ToSharedRef()]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,13)[Rule(Edge)]
            +SVerticalBox::Slot().AutoHeight()[High(40,Settings)];
        return Frame(DeckColor,Content,FMargin(19,13,19,16),T->bDeepSpace?Rose:Edge);
    }
    void BuildInspector()
    {
        if(!Inspector||!bMap)return;
        bRefreshHeader=false;ResetBook();NameField.Reset();
        auto* T=Station.Get();
        if(!CanInspect(T)){
            bDirectory=true;Station.Reset();
            Inspector->SetContent(DeviceDirectory());Next=0.;return;
        }
        FScopeLock Hold(&T->Lock);
        InspectorKey=SettingsKey(T);
        auto Content=SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)[DeviceHeading(T)]
          +SVerticalBox::Slot().FillHeight(1)[Controls(T)];
        Inspector->SetContent(Content);
        Next=0.;
    }
    void UpdateInspector(AFWTerminal* T)
    {
        FScopeLock Guard(&T->Lock);
        if(InspectorKey!=SettingsKey(T)&&!bEdit&&!(ChannelField&&ChannelField->HasAnyUserFocusOrFocusedDescendants())){
            if(T->bDeepSpace){bFlights=false;Query.Reset();}
            BuildInspector();
        }
        const bool Offline=!T->Running()||T->bStop;
        Put(MapStatus,Activity(T),Offline||T->bDeepSpace?Rose:Leaf);
        if(T->Launcher()){
            int Flying=0;for(const auto& M:T->Loads)Flying+=M.bShot;
            Put(MapMetric,PanelChinese()?FString::Printf(TEXT("待发 %d 包      装填 %d 包      在途 %d 包      额定 %d MW"),T->Ready.Num(),T->Loads.Num()-Flying,Flying,T->PowerMW()):
                FString::Printf(TEXT("Queued %d      Loading %d      In flight %d      %d MW"),T->Ready.Num(),T->Loads.Num()-Flying,Flying,T->PowerMW()),Light);
        }else{
            const FString Stock=T->Fluid()?Units(T->Litres,true):Units(T->StockCount(),false);
            Put(MapMetric,FWT("库存 ","Stock ")+Stock+FWT("      预约 ","      Reserved ")+ByBox(T->Incoming)+FWT("      额定 ","      ")+FString::FromInt(T->PowerMW())+TEXT(" MW"),Light);
        }
        UpdateBook(T);
        if(Velocity){
            const int32 Solid=T->MinuteCubes(false,T->bDeepSpace),Liquid=T->MinuteCubes(true,T->bDeepSpace);
            Put(Velocity,T->Launcher()?PairUnits(Solid,Liquid):PerCube(T->Fluid(),T->Fluid()?Liquid:Solid),Solid+Liquid?White:Muted);
        }
        if(T->bDeepSpace&&ShotTime)EjectionReadings(T);
    }
    void RefreshMap()
    {
        auto* Desk=Access.Get();
        if(!bMap||!Atlas||!Desk||!Pilot.IsValid())return;
        auto* Net=Desk->GetWorld()->GetSubsystem<UFWNetwork>();if(!Net)return;
        auto* T=Station.Get();
        if(!bDirectory&&!CanInspect(T)){
            ClearSelectionState();Station.Reset();T=nullptr;bDirectory=true;Region.Reset();RegionSet.Reset();BuildInspector();
            Notice(FWT("选中的设备已移除，请重新选择。","Selected device removed. Choose another."));
        }
        if(bDirectory){if(FPlatformTime::Seconds()>=NextBook){ListDevices(Net);NextBook=FPlatformTime::Seconds()+.55;}}
        else if(T)UpdateInspector(T);
        int32 Guns=0,Solid=0,Fluids=0,Connections=0,Peers=0;
        TArray<SFWAtlas::Pin> Pins;Pins.Reserve(Net->Members.Num());
        TSet<Ref> Direct;
        if(T&&T->Launcher()&&!T->bNetworked&&!T->bDeepSpace)for(auto Dest:T->Stations)if(Dest)Direct.Add(Ref(Dest.Get()));
        for(auto Weak:Net->Members)if(auto* A=Weak.Get();CanInspect(A)){
            SFWAtlas::Pin& Pin=Pins.AddDefaulted_GetRef();Pin.Terminal=Weak;
            Pin.Gun=A->Launcher();Pin.Pipe=A->Fluid();Pin.Selected=A==T;
            Pin.Title=TitleOf(A);
            Pin.Hazard=A->bDeepSpace;Pin.Offline=A->bStop||!A->Running();
            Pin.Detail=ShortCode(A)+TEXT("   ·   ")+Preset(A)+TEXT("   ·   ")+DistanceTo(A);
            if(A->Launcher())++Guns;else if(A->Fluid())++Fluids;else ++Solid;
            if(T&&A->Launcher()!=T->Launcher()&&!T->bDeepSpace&&!A->bDeepSpace){
                auto* Gun=T->Launcher()?T:A;
                auto* Port=T->Launcher()?A:T;
                Pin.Linked=Gun->bNetworked?(Port->bNetworked&&Port->Channel==Gun->Channel):
                    (T->Launcher()?Direct.Contains(Weak):Gun->Stations.Contains(Port));
                Pin.Auto=Gun->bNetworked;
                if(Pin.Linked){if(Pin.Auto)++Peers;else ++Connections;}
            }
        }
        Atlas->Show(MoveTemp(Pins),Pilot->GetActorLocation());
        Put(MapTotals,PanelChinese()?FString::Printf(TEXT("炮台  %d      固体站  %d      流体站  %d"),Guns,Solid,Fluids):
            FString::Printf(TEXT("Launchers  %d      Solid  %d      Fluid  %d"),Guns,Solid,Fluids),Light);
        Put(MapHelp,FWT("点击选择设备    ·    滚轮缩放    ·    拖动平移    ·    白点是你","Select a device   ·   Scroll to zoom   ·   Drag to pan   ·   White dot = you"),Light);
        if(FPlatformTime::Seconds()<HintUntil){Put(Message,Hint,Orange);return;}
        if(!T)Put(Message,Region.IsEmpty()?FWT("点击地图标记或列表中的设备，查看并修改设置。","Select a map marker or list entry to edit its settings."):
            FWT("标记重叠，请从列表选一台设备。","Overlapping markers. Choose a device from the list."),Light);
        else if(T->bDeepSpace)Put(Message,FWT("抛射中的货物点火后永久消失。","Ejected cargo is permanently lost after ignition."),Rose);
        else if(T->bNetworked)Put(Message,PanelChinese()?FString::Printf(TEXT("实线   指定路线 %d 条      ·      虚线   同频道设备 %d 台"),Connections,Peers):
            FString::Printf(TEXT("Solid   %d direct routes      ·      Dashed   %d channel peers"),Connections,Peers),Aqua);
        else Put(Message,PanelChinese()?FString::Printf(TEXT("实线   ·   %d 条指定路线，箭头指向接收站"),Connections):
            FString::Printf(TEXT("Solid   ·   %d direct routes, arrows point to receivers"),Connections),Orange);
    }
