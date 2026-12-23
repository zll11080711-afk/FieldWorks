    View ChannelEditor(AFWTerminal* T)
    {
        auto Body=SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Mark(Symbol::Link,20,T->bNetworked?Orange:Muted)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Text(T->bNetworked?FWT("频道","Channel"):FWT("预设频道","Preset channel"),14,T->bNetworked?Light:Muted,true)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(85,37,SAssignNew(ChannelField,SEditableTextBox).Tag(TEXT("FWChannel"))
              .Style(EditStyle()).Text(Txt(FString::FromInt(T->Channel))).Font(Font(15,true))
              .Justification(ETextJustify::Center).SelectAllTextWhenFocused(true).ClearKeyboardFocusOnCommit(true)
              .OnTextCommitted_Lambda([this](const FText& Value,ETextCommit::Type Why){
            auto* U=Station.Get();if(!U || !ChannelField)return;
            FString Digits=Value.ToString().TrimStartAndEnd();
            bool Valid=!Digits.IsEmpty() && Digits.Len()<=4;
            for(TCHAR C:Digits)if(C<TEXT('0') || C>TEXT('9'))Valid=false;
            if(Why!=ETextCommit::OnCleared)
            {
                if(Valid)U->SetNetwork(U->bNetworked,FCString::Atoi(*Digits));
                else Notice(FWT("请输入 0 至 9999 的频道号。","Enter a channel from 0 to 9999."));
            }
            if(ChannelField)ChannelField->SetText(Txt(FString::FromInt(U->Channel)));
            NextBook=0.;Refresh();
        }))];
        return Help(Body,T->bNetworked?
           FWT("输入 0 至 9999，回车生效。同频道的炮台会自动补货。","Enter a channel from 0 to 9999. Press Enter to apply."):
           FWT("先输入频道号并按回车。启用自动配货或频道补货后生效。","Choose a channel before enabling automatic supply or requests. Press Enter to save."));
    }
    View SearchBox(const FString& Prompt)
    {
        return SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)
              [SNew(SEditableTextBox).Tag(TEXT("FWSearch")).Style(EditStyle()).Font(Font(14)).HintText(Txt(Prompt)).Text(Txt(Query))
               .OnTextChanged_Lambda([this](const FText& Value){
                   Query=Value.ToString();NextBook=0.;Refresh();if(Book)Book->ScrollToStart();
               })]
            +SHorizontalBox::Slot().AutoWidth().Padding(10,0,0,0).VAlign(VAlign_Center)[Mark(Symbol::Search,22,Muted)];
    }
    View Ejection(AFWTerminal* T,View Top)
    {
        auto Content=SNew(SVerticalBox);
        auto Warning=SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,15,0)[Mark(Symbol::Alert,31,Rose)]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()[Text(FWT("所有力场包都会被永久抛弃","All field cubes will be lost"),17,White,true)]
           +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)[Text(FWT("包括已有库存和新进货物，点火后无法取回。","Includes queued and new cargo. Firing is final."),13,Rose)]];
        Content->AddSlot().AutoHeight().Padding(0,3,0,14)[Frame(Steel(0x40262c),Warning,FMargin(17,16),Steel(0x914351))];
        Content->AddSlot().AutoHeight()[High(49,SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Middle(Text(FWT("仰角  70°","Elevation  70°"),15,White,true))]
            +SHorizontalBox::Slot().FillWidth(1)[Middle(Text(FWT("单管充能  12 秒","Charge  12 s"),15,White,true))]
            +SHorizontalBox::Slot().FillWidth(1)[Middle(Text(FWT("最快  6 秒 / 包","Fastest  6 s / cube"),15,White,true))])];
        Content->AddSlot().AutoHeight().Padding(0,2,0,16)[Rule(Edge)];
        auto Counters=SNew(SHorizontalBox);
        for(int I=0;I<2;++I)
        {
            Record[I]=Text(TEXT("0"),21,White,true);Record[I+2]=Text(TEXT(""),13,Light);
            auto Info=SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight()[Text(I?FWT("流体累计","Fluids ejected"):FWT("固体累计","Solids ejected"),14,Muted)]
              +SVerticalBox::Slot().AutoHeight().Padding(0,8)[Record[I].ToSharedRef()]
              +SVerticalBox::Slot().AutoHeight()[Record[I+2].ToSharedRef()];
            Counters->AddSlot().FillWidth(1).Padding(I?6.f:0.f,0,I?0.f:6.f,0)[Frame(Well,Info,FMargin(15,14),Steel(0x3c444f))];
        }
        Content->AddSlot().AutoHeight()[Counters];
        Content->AddSlot().AutoHeight().Padding(0,16,0,0)[SAssignNew(TargetSummary,STextBlock).Text(FText::GetEmpty()).Font(Font(13)).ColorAndOpacity(Muted)];
        Content->AddSlot().FillHeight(1)[SNullWidget::NullWidget];
        Content->AddSlot().AutoHeight().Padding(0,6,0,11)[Rule(Edge)];
        ShotTime=Text(TEXT(""),15,White,true);
        Content->AddSlot().AutoHeight().Padding(0,0,0,4)[High(34,SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Mark(Symbol::Clock,18,Rose)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FWT("下次点火","Next launch"),14,Light)]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[ShotTime.ToSharedRef()])];
        return Card(Top,Content,Steel(0xac5055));
    }
    View Controls(AFWTerminal* T)
    {
        auto Top=SNew(SHorizontalBox);
        const auto Title=bBag?FWT("背包中的力场包","Inventory cubes"):bFlights?FWT("运输明细","Active shipments"):
            T->Launcher()?(T->bDeepSpace?FWT("深空抛射","Deep space"):T->bNetworked?FWT("自动配货","Automatic supply"):FWT("发射目标","Destinations")):
            T->Receiver()?FWT("接收清单","Requested materials"):FWT("原料与封装","Input and packing");
        Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(Title,18,T->bDeepSpace?Rose:White,true)];
        if(T->Launcher())
            Top->AddSlot().AutoWidth().Padding(0,2)[Fixed(144,35,KeyLabel(bBag||bFlights?FWT("返回","Back"):FWT("运输明细","Shipments"),
                bBag||bFlights?Symbol::Return:Symbol::List,[this]{bFlights=!bBag && !bFlights;bBag=false;Selected=FTransfer();Query.Reset();Rebuild();},KeyTone::Low,12))];
        else
        {
            PageTitle=Text(TEXT(""),13,Light);
            Top->AddSlot().AutoWidth().VAlign(VAlign_Center)[PageTitle.ToSharedRef()];
        }
        if(T->bDeepSpace && !bBag && !bFlights)return Ejection(T,Top);
        auto Body=SNew(SVerticalBox);
        if(T->Launcher() && !bBag && !bFlights)
        {
            Body->AddSlot().AutoHeight().Padding(0,0,0,11)[High(40,SNew(SHorizontalBox)
             +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
              [KeyLabel(FWT("指定站点","Choose stations"),Symbol::Inbound,[this]{Policy(false);},T->bNetworked?KeyTone::Tab:KeyTone::Check,14,T->bNetworked?Light:Orange)]
             +SHorizontalBox::Slot().FillWidth(1).Padding(3,0,0,0)
              [KeyLabel(FWT("自动配货","Auto supply"),Symbol::Link,[this]{Policy(true);},T->bNetworked?KeyTone::Check:KeyTone::Tab,14,T->bNetworked?Orange:Light)])];
        }
        if(T->bNetworked && !bBag && !bFlights)
        {
            PageInfo=Text(TEXT(""),13,Light);
            Body->AddSlot().AutoHeight().Padding(0,1,0,10)[High(25,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Mark(Symbol::Link,19,Orange)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[PageInfo.ToSharedRef()] )];
        }
        else if(T->Launcher() && !bBag && !bFlights)
        {
            PageInfo=Text(TEXT(""),13,Leaf);
            Body->AddSlot().AutoHeight().Padding(0,0,0,10)[High(35,SNew(SHorizontalBox)
               +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[PageInfo.ToSharedRef()]
               +SHorizontalBox::Slot().AutoWidth()[Fixed(151,35,Help(KeyLabel(T->bPairs?FWT("成对派送","Paired"):FWT("逐包轮转","Round robin"),
                  Symbol::Return,[this]{if(auto* S=Station.Get()){S->ChangePairMode();Rebuild();}},KeyTone::Low,12,Light),
                   FWT("切换逐包轮转和同站成对派送。单包不等第二包。","Alternate per cube or send a pair to one station. One cube never waits for a partner.")))])];
        }
        if(!bFlights)
        {
            const FString Search=T->Launcher() && !bBag?FWT("搜索站点或材料","Find a station or material"):FWT("搜索材料名称","Search materials");
            Body->AddSlot().AutoHeight().Padding(0,0,0,11)[High(38,SearchBox(Search))];
        }
        if(T->bNetworked && !bBag && !bFlights)
        {
            TargetSummary=Text(TEXT(""),12,Muted);
            Body->AddSlot().AutoHeight().Padding(0,0,0,8)[TargetSummary.ToSharedRef()];
        }
        Body->AddSlot().FillHeight(1)[SAssignNew(Book,SScrollBox)];
        Body->AddSlot().AutoHeight().Padding(0,11,0,9)[Rule(Edge)];
        if(bBag)
        {
            auto Drop=Frame(Well,Middle(Text(FWT("拖到此处取回，双击列表装入","Drop here to take back. Double-click a row to load."),13,Aqua)),FMargin(5),Steel(0x39728a));
            Body->AddSlot().AutoHeight()[High(43,SNew(SCargoArea).Tag(TEXT("FWBagDrop")).Drop([this](const FTransfer& D){if(!D.FromBag)Transfer(D);})[Drop])];
        }
        else
        {
            Velocity=Text(TEXT(""),15,White,true);
            Body->AddSlot().AutoHeight()[High(27,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Mark(Symbol::Clock,18,Aqua)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(T->Receiver()?FWT("近 60 秒入库","Received · 60 s"):T->Packer()?FWT("近 60 秒封装","Packed · 60 s"):
                      T->bDeepSpace?FWT("近 60 秒抛射","Ejected · 60 s"):FWT("近 60 秒发出","Sent · 60 s"),14,Light)]
                +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[Velocity.ToSharedRef()])];
        }
        return Card(Top,Body,T->bDeepSpace?Steel(0xac5055):Edge);
    }

    int32 LineCount=0;
    // Keep the viewport, search field and scroll offset. Only replace cells
    // whose underlying order or inventory changed.
    template<class Make>
    void LineItem(const FString& Key,Make Build)
    {
        int32 I=LineCount++;
        if(!Rows.IsValidIndex(I))
        {
            auto Holder=SNew(SBox);Book->AddSlot().Padding(0,0,5,5)[Holder];
            Rows.Add(Holder);RowText.Add(FString());
        }
        if(RowText[I]==Key)return;
        Rows[I]->SetContent(Build());RowText[I]=Key;
    }
    static View ItemRow(Kind K,const FString& Title,const FString& Sub,View Action,FLinearColor Hue=White)
    {
        auto Row=SNew(SHorizontalBox);
        if(K)Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,11,0)[Fixed(39,39,Picture(K))];
        auto Labels=SNew(SVerticalBox);
        Labels->AddSlot().AutoHeight()[Help(Text(Title,14,Hue,true),Title)];
        if(!Sub.IsEmpty())Labels->AddSlot().AutoHeight().Padding(0,3,0,0)[Help(Text(Sub,12,Muted),Sub)];
        Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Labels];
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(9,0,0,0)[Action];
        return High(50,Row);
    }
    void BringUpBag()
    {
        auto* Bag=Pilot.IsValid()?Pilot->GetInventory():nullptr;if(!Bag)return;
        TArray<Kind> Order;
        TMap<Kind,int32> Counts;
        for(int32 I=0;I<Bag->GetSizeLinear();++I)
        {
            FInventoryStack Stack;
            if(!Bag->GetStackFromIndex(I,Stack) || !Stack.HasItems() || Stack.Item.HasState())continue;
            Kind K=Stack.Item.GetItemClass();auto* D=UFWPackage::FromPack(K);if(!D)continue;
            if(!NameOf(D->Material).Contains(Query))continue;
            if(!Counts.Contains(K))Order.Add(K);
            Counts.FindOrAdd(K)+=Stack.NumItems;
        }
        for(auto K:Order)
        {
            const int32 Count=Counts[K];const auto* D=UFWPackage::FromPack(K);
            LineItem(FString::Printf(TEXT("bag:%p:%d:%d"),K.Get(),Count,int(Selected.Item==K && Selected.FromBag)),[&]()->View{
                FTransfer Data;Data.Source=Station;Data.Item=K;Data.Pack=true;Data.FromBag=true;
                auto Action=Fixed(114,35,KeyText(FWT("装入一包","Load one"),[this,Data]{Transfer(Data);},KeyTone::Base,12));
                auto Line=ItemRow(D->Material,NameOf(D->Material),ByBox(Count)+TEXT("   ·   ")+PerCube(D->bPipe),Action);
                return SNew(SCargoArea).Tag(TEXT("FWBagCell")).Value(Data).Cursor(EMouseCursor::Hand)
                    .Pick([this](const FTransfer& V,bool Quick){PickCargo(V,Quick);})
                    .Drop([this](const FTransfer& V){if(!V.FromBag)Transfer(V);})
                    [Frame(Well,Line,FMargin(11,4),Selected.Item==K && Selected.FromBag?Orange:Edge)];
            });
        }
    }
    void BringUpFlights(AFWTerminal* T)
    {
        for(const auto& M:T->Loads)
        {
            const FString Destination=M.Disposing()?FWT("深空抛射","Deep space"):TitleOf(M.Port.Get());
            const FString Status=M.bShot?FWT("在途","Flying"):M.bLeft?FWT("左管装填","Left barrel"):FWT("右管装填","Right barrel");
            const FString Remaining=FString::Printf(TEXT("%.1f s"),M.bShot?M.Duration-M.Age:-M.Age);
            const FString Label=NameOf(M.Raw)+TEXT("   →   ")+Destination;
            const FString Sub=Status+TEXT("    ·    ")+PerCube(UFWPackage::Lookup(M.Raw) && UFWPackage::Lookup(M.Raw)->bPipe);
            LineItem(Label+Sub+Remaining,[&]{return Frame(Well,ItemRow(M.Raw,Label,Sub,Text(Remaining,14,M.Disposing()?Rose:Aqua,true)),FMargin(12,4),Edge);});
        }
    }
    void ListManual(AFWTerminal* T)
    {
        auto* Net=T->GetWorld()->GetSubsystem<UFWNetwork>();if(!Net)return;
        struct FStop {TWeakObjectPtr<AFWTerminal> Ref; FString Name,Accepts; double Distance;int32 Index;bool Live;};
        TArray<FStop> Stops;
        int32 Live=0;
        for(auto Weak:Net->Members)if(auto* U=Weak.Get();U && U->Receiver() && !U->GetIsDismantled())
        {
            auto Title=TitleOf(U);
            FString Materials;
            for(auto K:U->Filters){if(!Materials.IsEmpty())Materials+=TEXT(" · ");Materials+=NameOf(K);}
            const int32 Order=T->Stations.IndexOfByKey(U);
            const bool Active=U->Running() && !U->bStop;
            if(Order>=0 && Active)++Live;
            if(!Title.Contains(Query) && !Materials.Contains(Query))continue;
            Stops.Add({Weak,Title,Materials,FVector::Dist(U->GetActorLocation(),T->GetActorLocation())*.01,Order,Active});
        }
        const int32 Picked=T->Stations.Num();
        FString Summary=Picked?(PanelChinese()?FString::Printf(TEXT("已选 %d 站   ·   %d 在线"),Picked,Live):FString::Printf(TEXT("%d selected   ·   %d online"),Picked,Live)):
                                FWT("请选择一个或多个接收站","Choose one or more stations");
        Put(PageInfo,Summary,Live?Leaf:Orange);
        Stops.StableSort([](const FStop& X,const FStop& Y){
            if(X.Index==Y.Index)return X.Distance<Y.Distance;
            return X.Index!=INDEX_NONE && (Y.Index==INDEX_NONE || X.Index<Y.Index);
        });
        for(const auto& Dest:Stops)
        {
            auto Ref=Dest.Ref;
            const bool Marked=Dest.Index>=0;
            auto* U=Ref.Get();if(!U)continue;
            const FString Info=Dest.Accepts.IsEmpty()?FWT("未选择材料","No materials selected"):Dest.Accepts;
            const bool Space=FWPlan::FreeSlots(U->Fluid(),U->Bins.Num(),U->Litres,U->Incoming)>0;
            const auto Tint=!Dest.Live?Rose:Space?Leaf:Orange;
            const auto Dist=Range(Dest.Distance);
            const FString Flag=!Dest.Live?FWT("离线","Offline"):Space?Dist:FWT("已满","Full");
            LineItem(FString::Printf(TEXT("%p_%d_"),U,Dest.Index)+Dest.Name+Info+Flag,[&]()->View{
                auto Contents=SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(1,0,12,0)
                        [Fixed(26,26,Marked?Middle(Text(FString::FromInt(Dest.Index+1),13,Orange,true)):Middle(Mark(Symbol::Plus,18,Muted)))]
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                        [ItemRow(nullptr,Dest.Name,Info,Middle(SNew(SHorizontalBox)
                          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Dot(Tint,9)]
                          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(Flag,13,Light)]),Marked?Orange:White)];
                return Help(Press(Contents,[this,Ref]{
                    auto* S=Station.Get();auto* Node=Ref.Get();if(!S || !Node || Node->GetIsDismantled())return;
                    {FScopeLock Guard(&S->Lock);
                     if(!S->Stations.RemoveSingle(Node))S->Stations.Add(Node);
                     else for(auto& Cur:S->Cursors)if(Cur.Previous==Node)Cur.bPartner=false;}
                    NextBook=0.;Refresh();
                },Marked?KeyTone::Check:KeyTone::Low,FMargin(10,4)),Dest.Name+TEXT("   ")+Dist+TEXT("\n")+Info);
            });
        }
    }
    void ModifyDemand(Kind K,int32 Offset)
    {
        auto* T=Station.Get();if(!T)return;
        T->SetTarget(K,T->TargetCubes(K)+Offset);NextBook=0.;Refresh();
    }
    void PickMaterial(Kind K)
    {
        if(auto* T=Station.Get())
        {
            if(!T->SwitchFilter(K))
                Notice(FWT("储罐、在途货物或管道中仍有另一种介质。","Another fluid remains in storage, in transit or in a pipe."));
            else HintUntil=0.;
            NextBook=0.;Refresh();if(Book && Query.IsEmpty())Book->ScrollToStart();
        }
    }
    void ListMaterials(AFWTerminal* T)
    {
        struct Entry{Kind Id;FString Name;bool Chosen=false;};
        TArray<Entry> List;
        int32 TotalTargets=0;
        for(auto K:T->Filters)TotalTargets+=T->TargetCubes(K);
        if(MaterialNames.IsEmpty())
        {
            // A culture change rebuilds the panel. Names and ordering remain
            // constant while storage quantities are changing.
            for(auto* P:UFWPackage::All())if(P->Material && P->bPipe==T->Fluid())
                MaterialNames.Add(MaterialRow{P->Material,NameOf(P->Material),P->Material->GetName()});
            MaterialNames.Sort([](const MaterialRow& A,const MaterialRow& B){return A.Name<B.Name;});
        }
        TSet<Kind> Present;
        if(T->Packer())
        {
            if(T->Fluid()){if(T->Litres>0 && T->Liquid)Present.Add(T->Liquid);}
            else for(const auto& B:T->Bins)if(B.Units>0)Present.Add(B.Kind);
        }
        else for(auto K:T->Filters)Present.Add(K);
        List.Reserve(MaterialNames.Num());
        for(bool First:{true,false})for(const auto& Row:MaterialNames)
        {
            if(Present.Contains(Row.Id)!=First)continue;
            if(!Query.IsEmpty() && !Row.Name.Contains(Query) && !Row.Key.Contains(Query))continue;
            List.Add({Row.Id,Row.Name,First});
        }
        if(T->Packer())
            Put(PageTitle,PanelChinese()?FString::Printf(TEXT("可封装 %d 种"),List.Num()):FString::Printf(TEXT("%d materials"),List.Num()),Light);
        else
        {
            Put(PageTitle,PanelChinese()?FString::Printf(TEXT("已选 %d 种"),T->Filters.Num()):FString::Printf(TEXT("%d selected"),T->Filters.Num()),Light);
            if(T->bNetworked)
            {
                int32 Guns=0;
                if(auto* N=T->GetWorld()->GetSubsystem<UFWNetwork>())
                    for(auto Weak:N->Members)if(auto* X=Weak.Get();X && X->Launcher() && X->Running() &&
                        X->bNetworked && !X->bStop && !X->bDeepSpace && X->Channel==T->Channel)++Guns;
                Put(PageInfo,PanelChinese()?FString::Printf(TEXT("同频道在线炮台  %d"),Guns):FString::Printf(TEXT("Launchers online   %d"),Guns),Guns?Leaf:Muted);
                Put(TargetSummary,TotalTargets>FWPlan::Slots?
                    FWT("目标合计超过 16 格，各材料共用可用空间。","Targets exceed 16 shared slots. Available space limits intake."):
                    FWT("用 − / + 调整目标库存，每次补一整包。","Use − / + to set target stock in whole cubes."),
                    TotalTargets>FWPlan::Slots?Orange:Muted);
            }
        }
        for(const auto& E:List)
        {
            const Kind K=E.Id;
            const int32 Target=T->TargetCubes(K),Have=E.Chosen?T->StockOf(K):0,Pending=T->Booked.FindRef(K);
            const auto Key=FString::Printf(TEXT("%p_%d_%d_%d_%d"),K.Get(),int(E.Chosen),Target,Have,Pending);
            LineItem(Key,[&]()->View{
                if(T->Packer())
                {
                    const auto Sub=Have?FWT("原料  ","Input  ")+Units(Have,T->Fluid()):FWT("每包  ","Per cube  ")+PerCube(T->Fluid());
                    if(Have && !T->Fluid())
                    {
                        FTransfer Data;Data.Source=Station;Data.Item=K;
                        return Frame(Well,ItemRow(K,E.Name,Sub,Fixed(92,33,KeyText(FWT("取原料","Take"),[this,Data]{Transfer(Data);},KeyTone::Base,12))),FMargin(10,4));
                    }
                    return Frame(Well,ItemRow(K,E.Name,Sub,Mark(T->Fluid()?Symbol::Water:Symbol::Cargo,19,Muted)),FMargin(10,2),Steel(0x3b454e));
                }
                if(E.Chosen && T->bNetworked)
                {
                    auto Adjust=SNew(SHorizontalBox)
                     +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                      [Fixed(30,33,TagView(KeyIcon(Symbol::Minus,[this,K]{ModifyDemand(K,-1);},KeyTone::Base,16,Target<=1?Muted:White),TEXT("FWTargetLess")))]
                     +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                      [Fixed(97,47,Middle(SNew(SVerticalBox)
                       +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(FWT("目标库存","Target"),11,Muted)]
                       +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(PerCube(T->Fluid(),Target),13,Orange,true)]))]
                     +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                      [Fixed(30,33,TagView(KeyIcon(Symbol::Plus,[this,K]{ModifyDemand(K,1);},KeyTone::Base,16,Target>=FWPlan::Slots?Muted:White),TEXT("FWTargetMore")))]
                     +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9,0,0,0)
                      [Help(Fixed(32,33,TagView(KeyIcon(Symbol::Close,[this,K]{PickMaterial(K);},KeyTone::Flat,17,Light),TEXT("FWUnselect"))),FWT("取消接收此材料","Remove request"))];
                    const auto Sub=FWT("库存 ","Stock ")+Units(Have,T->Fluid())+FWT("  ·  预约 ","  +  ")+PerCube(T->Fluid(),Pending);
                    return Frame(Well,ItemRow(K,E.Name,Sub,Adjust),FMargin(10,5),Steel(0x735137));
                }
                auto Action=Mark(E.Chosen?Symbol::Check:Symbol::Plus,19,E.Chosen?Orange:Muted);
                return Press(ItemRow(K,E.Name,E.Chosen?FWT("已选择，再次点击取消","Selected, click to remove"):FString(),Action,E.Chosen?Orange:White),
                         [this,K]{PickMaterial(K);},E.Chosen?KeyTone::Check:KeyTone::Low,FMargin(11,2));
            });
        }
    }
    void ListChannel(AFWTerminal* T)
    {
        auto* Net=T->GetWorld()->GetSubsystem<UFWNetwork>();if(!Net)return;
        TMap<Kind,int32> Supply;
        int32 Launchers=0,ReceiverCount=0,TotalStock=0,Due=0,InFlight=0,Short=0;
        for(auto Weak:Net->Members)
            if(auto* X=Weak.Get();X && X->Launcher() && !X->GetIsDismantled())
            {
                FScopeLock Read(&X->Lock);
                if(!X->bNetworked || X->Channel!=T->Channel || X->bDeepSpace || X->bStop || !X->Running())continue;
                ++Launchers;
                for(auto K:X->Ready)if(auto* Package=UFWPackage::FromPack(K))
                {++Supply.FindOrAdd(Package->Material);++TotalStock;}
            }
        struct Request {AFWTerminal* Node; Kind K; FString Name; int32 Now,Waiting,Goal,Gap; EFWGate Gate; double RangeM;};
        TArray<Request> Sinks;
        if(auto* Ports=Net->ChannelPorts(T->Channel))
            for(auto W:*Ports)if(auto* U=W.Get();U && !U->GetIsDismantled())
            {
                ++ReceiverCount;FScopeLock Read(&U->Lock);Due+=U->Incoming;
                // Use the same slots as the receiver panel. Committed freight
                // stays on its destination even if the gun changes modes.
                InFlight+=FMath::CountBits(U->AirborneMask);
                const FString Where=TitleOf(U);
                for(auto K:U->Filters)
                {
                    const int32 In=U->Booked.FindRef(K),Gap=U->DemandGap(K);
                    Short+=Gap;
                    if(!Where.Contains(Query) && !NameOf(K).Contains(Query))continue;
                    int32 Available=0;auto Result=U->Intake(K,Available);
                    Sinks.Add({U,K,Where,U->StockOf(K),In,U->TargetCubes(K),Gap,Result,FVector::Dist(U->GetActorLocation(),T->GetActorLocation())*.01});
                }
            }
        Sinks.StableSort([](const Request& A,const Request& B){
            if(A.Gate!=B.Gate)return A.Gate>B.Gate;
            return FWPlan::MoreUrgent({A.Gap,A.Goal,A.RangeM},{B.Gap,B.Goal,B.RangeM});
        });
        Put(PageInfo,PanelChinese()?FString::Printf(TEXT("%d 门炮在线  ·  %d 座接收站"),Launchers,ReceiverCount):
            FString::Printf(TEXT("Launchers online   %d     ·     Receivers   %d"),Launchers,ReceiverCount),ReceiverCount?Leaf:Muted);
        Put(TargetSummary,PanelChinese()?FString::Printf(TEXT("全频道     待发 %d 包     预约 %d 包（在途 %d）    缺口 %d 包"),TotalStock,Due,InFlight,Short):
            FString::Printf(TEXT("Queued %d      Reserved %d (%d in flight)      Short %d"),TotalStock,Due,InFlight,Short),Light);
        for(auto& R:Sinks)
        {
            const bool Pipe=R.Node->Fluid();const int SupplyCount=Supply.FindRef(R.K);
            const FString Label=NameOf(R.K)+TEXT("   ·   ")+R.Name;
            const FString Stock=Inventory(R.Now,Pipe)+TEXT(" / ")+PerCube(Pipe,R.Goal)+
                (PanelChinese()?FString::Printf(TEXT("    预约 %d 包    待发 %d 包"),R.Waiting,SupplyCount):
                    FString::Printf(TEXT("    %d booked    %d ready"),R.Waiting,SupplyCount));
            const auto Info=R.Gate==EFWGate::Ready?FWT("缺 ","Need ")+ByBox(R.Gap):RouteText(R.Gate,true);
            const FLinearColor Hue=R.Gate==EFWGate::Ready?(SupplyCount?Aqua:Orange):R.Gate==EFWGate::Satisfied?Leaf:Muted;
            LineItem(Label+Stock+Info+Range(R.RangeM),[&]() -> View{
                auto Right=SNew(SVerticalBox)
                 +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Text(Info,12,Hue,true)]
                 +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0).HAlign(HAlign_Right)[Text(Range(R.RangeM),11,Muted)];
                return Help(Frame(Well,ItemRow(R.K,Label,Stock,Right),FMargin(10,5),Steel(0x3d4854)),
                    R.Gate==EFWGate::Ready && !SupplyCount?FWT("同频道在线炮台没有这种货包。","No online launcher in this channel has this material."):
                    FWT("待发是整个频道中此材料的可用数量。预约包含装填中和在途的包。","Supply is shared across the channel. Reservations include loading and in-flight cubes."));
            });
        }
    }
    void UpdateBook(AFWTerminal* T)
    {
        if(!Book)return;
        const double Time=FPlatformTime::Seconds();
        if(NextBook>Time)return;
        NextBook=Time+(bFlights?.19:.55);
        LineCount=0;
        if(bBag)BringUpBag();
        else if(bFlights)BringUpFlights(T);
        else if(T->Launcher()){if(T->bNetworked)ListChannel(T);else ListManual(T);}
        else ListMaterials(T);
        if(!LineCount)
        {
            const auto Empty=!Query.IsEmpty()?FWT("没有匹配项","No results"):
                bFlights?FWT("暂无运输任务","No active shipments"):
                bBag?FWT("背包里没有力场包","No field cubes in inventory"):
                T->Launcher() && T->bNetworked?FWT("等待同频道的接收站提出需求","Waiting for requests on this channel"):
                FWT("先建造接收站并选择材料","Build a receiver and choose materials");
            LineItem(Empty,[&]{return High(115,Middle(Text(Empty,14,Muted)));});
        }
        while(Rows.Num()>LineCount){Book->RemoveSlot(Rows.Last().ToSharedRef());Rows.Pop();RowText.Pop();}
    }
