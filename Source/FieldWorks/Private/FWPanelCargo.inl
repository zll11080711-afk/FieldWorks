    struct Cell
    {
        Kind Raw,BoxType;
        int32 Slot=INDEX_NONE,Qty=0;
        bool Pipe=false,Reserved=false,Flying=false;
    };
    void Transfer(const FTransfer& D)
    {
        auto* T=Station.Get();if(!T || D.Source.Get()!=T || !D.Item || !Pilot.IsValid())return;
        auto* Bag=Pilot->GetInventory();
        bool Ok=D.FromBag?T->LoadFromPlayer(Bag,D.Item):T->MoveToPlayer(Bag,D.Item,D.Pack,D.Slot);
        if(Ok)Notice(D.FromBag?FWT("已从背包装入一包。","Cube loaded from inventory."):FWT("已取回到背包。","Moved to inventory."),1.8);
        else Notice(D.FromBag?FWT("请检查背包和炮台的剩余空间。","Check your inventory and the free slots."):
            FWT("背包已满，或货物已离开原位。","Inventory full or cargo already moved."));
        Selected=FTransfer();NextBook=0.;Refresh();
    }
    void PickCargo(const FTransfer& D,bool Quick)
    {
        if(Quick){Transfer(D);return;}
        Selected=D;HintUntil=0.;Refresh();
    }
    View SlotTile(const Cell& Tile,AFWTerminal* T)
    {
        if(!Tile.Raw)
        {
            auto Empty=Frame(Well,SNullWidget::NullWidget,FMargin(0),Steel(0x3d4854));
            if(!T->Launcher())return Empty;
            return Help(Press(SNullWidget::NullWidget,[this]{if(!bBag){bBag=true;bFlights=false;Query.Reset();Rebuild();}},KeyTone::Low),
                FWT("打开背包，选择要装入的力场包","Show the cubes in your inventory"));
        }
        const Kind Item=Tile.BoxType?Tile.BoxType:Tile.Raw;
        const bool Chosen=Selected.Item==Item && !Selected.FromBag && Tile.Slot==Selected.Slot && !Tile.Reserved;
        const bool CanPick=!Tile.Reserved && (Tile.BoxType || !Tile.Pipe);
        const FString CaptionText=Tile.Reserved?(T->Receiver()?(Tile.Flying?FWT("在途","Flying"):FWT("预约","Booked")):FWT("装填","Load")):
                     Tile.Pipe?Units(Tile.Qty,true):TEXT("×")+FString::FromInt(Tile.Qty);
        const FLinearColor Rim=Chosen?Orange:Tile.Reserved?Steel(0x37768b):Steel(0x586571);
        auto Img=Picture(Tile.Raw,true);
        if(Tile.Reserved)Img->SetRenderOpacity(.62f);
        const int Size=T->Receiver()?48:56;
        auto Canvas=SNew(SOverlay)
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0,0,17,0)[Fixed(Size,Size,Img)]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(2)
             [Box(Tile.Reserved?Steel(0x164153):Steel(0x10161b,.86f),
                   Text(CaptionText,Tile.Pipe?11:13,Tile.Reserved?Aqua:White,true),FMargin(4,1),true)];
        auto Square=Frame(Chosen?Steel(0x443329):Tile.Reserved?Steel(0x1d303b):Steel(0x202730),
            Canvas,FMargin(2),Rim,Chosen?2.f:1.f);
        FString Tip=NameOf(Tile.Raw)+TEXT("   ")+Units(Tile.Qty,Tile.Pipe);
        if(T->Launcher() && !Tile.Reserved)
        {
            if(T->bDeepSpace)Tip+=FWT("\n待抛射，点火后永久消失。","\nQueued for permanent ejection.");
            else Tip+=TEXT("\n")+RouteText(GateFor(T,Tile.Raw),T->bNetworked);
        }
        if(Tile.Reserved)Tip+=T->Receiver()?FWT("\n已预约该格，抵达后解包。","\nReserved for an incoming cube."):FWT("\n切回物流可退回尚未发射的包。","\nSelect Logistics to restore an unfired cube.");
        if(!CanPick)return Help(Square,Tip);
        FTransfer D;D.Source=T;D.Item=Item;D.Slot=Tile.Slot;D.Pack=Tile.BoxType!=nullptr;
        Tip+=FWT("\n选择后点取回，或双击快速取回。","\nSelect and take, or double-click to transfer.");
        return Help(SNew(SCargoArea).Tag(TEXT("FWStockCell")).Value(D)
            .Pick([this](const FTransfer& V,bool Quick){PickCargo(V,Quick);})
            .Cursor(EMouseCursor::Hand)[Square],Tip);
    }
    void FillGrid(AFWTerminal* T)
    {
        TArray<Cell,TInlineAllocator<16>> Items;
        const int32 Limits=T->Receiver()?FWPlan::Slots:FWPlan::ShellLimit;
        Items.SetNum(Limits);
        if(T->Receiver())
        {
            if(T->Fluid())
            {
                int32 Left=T->Litres;
                for(int32 Slot:T->FluidCells)if(Items.IsValidIndex(Slot) && Left>0)
                {
                    auto& C=Items[Slot];C.Raw=T->Liquid;C.Slot=Slot;C.Pipe=true;
                    C.Qty=FMath::Min(Left,FWPlan::FluidBatch);Left-=C.Qty;
                }
            }
            else for(auto& B:T->Bins)if(Items.IsValidIndex(B.Slot))
            {
                auto& C=Items[B.Slot];C.Raw=B.Kind;C.Slot=B.Slot;C.Qty=B.Units;
            }
            for(int32 I=0;I<Limits;++I)if(!Items[I].Raw && (T->ReservedMask&(1u<<I)))
            {
                auto& C=Items[I];C.Raw=T->IncomingAt[I];C.Pipe=T->Fluid();
                C.Reserved=true;C.Flying=(T->AirborneMask&(1u<<I))!=0;C.Slot=I;C.Qty=C.Pipe?FWPlan::FluidBatch:FWPlan::SolidBatch;
            }
        }
        else
        {
            int J=0;
            auto ReserveTile=[&]()->Cell&{if(!Items.IsValidIndex(J))Items.AddDefaulted();return Items[J++];};
            for(auto K:T->Ready)if(const auto* Pack=UFWPackage::FromPack(K))
            {
                Cell& C=ReserveTile();C.Slot=J-1;C.Raw=Pack->Material;C.BoxType=K;C.Pipe=Pack->bPipe;C.Qty=Pack->Batch();
            }
            for(const auto& M:T->Loads)if(M.Disposing() && !M.bShot)
            {
                if(const auto* Pack=UFWPackage::Lookup(M.Raw))
                {
                    Cell& C=ReserveTile();C.Raw=M.Raw;C.Pipe=Pack->bPipe;C.Qty=Pack->Batch();C.Reserved=true;
                }
            }
        }
        if(Selected.Item && !Selected.FromBag &&
            !Items.ContainsByPredicate([this](const Cell& C){return !C.Reserved && (C.BoxType?C.BoxType:C.Raw)==Selected.Item && C.Slot==Selected.Slot;}))
            Selected=FTransfer();
        FString Key=FString::Printf(TEXT("%p:%d:%d"),Selected.Item.Get(),Selected.Slot,int32(Selected.FromBag));
        for(const auto& C:Items)if(C.Raw)
        {
            Key+=FString::Printf(TEXT(";%p:%d/%d:%d"),C.Raw.Get(),C.Slot,C.Qty,C.Flying?2:int(C.Reserved));
            if(T->Launcher() && !C.Reserved)Key+=FString::FromInt(int(GateFor(T,C.Raw)));
        }
        if(Key==GridKey)return;
        GridKey=MoveTemp(Key);
        // Commit the changed grid and its inventory / supply rows together.
        if(!bBag && (T->Launcher() || (T->Receiver() && T->bNetworked)))NextBook=0.;
        auto Layout=SNew(SVerticalBox);
        const bool Overflow=Items.Num()>Limits;
        TSharedPtr<SHorizontalBox> Row;
        for(int32 I=0;I<((Items.Num()+3)/4)*4;++I)
        {
            if(I%4==0)
            {
                Row=SNew(SHorizontalBox);
                if(Overflow)Layout->AddSlot().AutoHeight()[High(78,Row.ToSharedRef())];
                else Layout->AddSlot().FillHeight(1)[Row.ToSharedRef()];
            }
            Row->AddSlot().FillWidth(1).Padding(4)[Items.IsValidIndex(I)?SlotTile(Items[I],T):SlotTile(Cell{},T)];
        }
        if(Overflow)Grid->SetContent(SNew(SScrollBox)+SScrollBox::Slot()[Layout]);
        else Grid->SetContent(Layout);
    }
    View MeterRow(int Side)
    {
        Track[Side]=Text(TEXT(""),13,Light,true);
        Percent[Side]=Text(TEXT(""),13,Aqua,true);
        Batch[Side]=Text(TEXT(""),13,Muted);
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)[SNew(SHorizontalBox)
              +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,13,0)[Track[Side].ToSharedRef()]
              +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Batch[Side].ToSharedRef()]
              +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Percent[Side].ToSharedRef()]]
            +SVerticalBox::Slot().AutoHeight()[High(11,SAssignNew(Bars[Side],SLevelBar))];
    }
    View Storage(AFWTerminal* T)
    {
        auto Top=SNew(SHorizontalBox);
        const FString Title=T->Launcher()?FWT("货物装填","Cargo loading"):T->Packer()?FWT("封装成品","Packed cubes"):FWT("接收库存","Receiver storage");
        Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(Title,18,White,true)];
        if(T->Launcher())
        {
            auto BagButton=KeyLabel(FWT("背包","Inventory"),Symbol::Bag,[this]{
                bBag=!bBag;bFlights=false;Query.Reset();Selected=FTransfer();Rebuild();
            },bBag?KeyTone::Active:KeyTone::Low,12);
            Top->AddSlot().AutoWidth().Padding(4,2)[Fixed(119,35,SNew(SCargoArea)
                .Drop([this](const FTransfer& D){if(!D.FromBag)Transfer(D);})[BagButton])];
        }
        if(T->Fluid() && T->bStop)
            Top->AddSlot().AutoWidth().Padding(4,2)[Fixed(158,35,KeyText(FWT("排空尾料","Drain remainder"),[this]{Purge();},KeyTone::Low,12,Rose))];
        if(!T->Fluid() || T->Packer())
            Top->AddSlot().AutoWidth().Padding(4,2,0,2)[Fixed(107,35,SNew(SCargoArea)
                .Drop([this](const FTransfer& D){if(!D.FromBag)Transfer(D);})
                [KeyLabel(FWT("取回","Take"),Symbol::Inbound,[this]{
                    if(Selected.Item && !Selected.FromBag)Transfer(Selected);
                    else Notice(FWT("请先选择要取回的货物，或直接双击货格。","Select a slot first or double-click a cube."));
                },KeyTone::Low,12)])];
        StockInfo=Text(TEXT(""),14,Light);
        Detail=Text(TEXT(""),13,Muted,true);
        auto Body=SNew(SVerticalBox);
        Body->AddSlot().AutoHeight().Padding(2,0,2,6)[High(26,SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[StockInfo.ToSharedRef()]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).MaxDesiredWidth(235)[Detail.ToSharedRef()]])];
        Body->AddSlot().FillHeight(1)[SNew(SCargoArea).Tag(TEXT("FWGrid"))
            .Drop([this](const FTransfer& D){if(D.FromBag)Transfer(D);})
            [SAssignNew(Grid,SBox)]];
        Body->AddSlot().AutoHeight().Padding(3,12,3,11)[Rule(Edge)];
        if(T->Launcher())
        {
            Body->AddSlot().AutoHeight().Padding(3,0,3,10)[MeterRow(0)];
            Body->AddSlot().AutoHeight().Padding(3,0,3,0)[MeterRow(1)];
        }
        else
        {
            if(T->Packer())Body->AddSlot().AutoHeight().Padding(2,0,2,9)[High(41,SAssignNew(ReserveInfo,SBox))];
            Body->AddSlot().AutoHeight().Padding(3,1,3,0)[MeterRow(0)];
        }
        return Card(Top,Body);
    }
