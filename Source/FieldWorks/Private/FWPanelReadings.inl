    static FString RouteText(EFWGate Gate,bool Network)
    {
        switch(Gate)
        {
            case EFWGate::NoTarget:return Network?FWT("频道暂无接收站","No receiver on channel"):FWT("请选择接收站","Choose a destination");
            case EFWGate::WrongKind:return Network?FWT("暂无匹配需求","No matching request"):FWT("没有站点接收","Not accepted");
            case EFWGate::Offline:return FWT("接收站离线","Offline");
            case EFWGate::Conflict:return FWT("管网介质冲突","Fluid mismatch");
            case EFWGate::Satisfied:return FWT("无需补货","Stock covered");
            case EFWGate::Full:return FWT("接收站已满","Full");
            case EFWGate::Ready:return FWT("等待装填","Ready to load");
        }
        return FString();
    }
    FString Activity(AFWTerminal* T)
    {
        if(!T->Running())return FWT("未供电或待机","No power or standby");
        if(T->bStop)return T->Launcher() && (!T->bDeepSpace || T->FinishingDelivery()) && !T->Loads.IsEmpty()?
                FWT("已暂停新任务","Intake paused"):FWT("已暂停","Paused");
        if(T->Launcher())
        {
            if(T->FinishingDelivery())return FWT("完成原配送后抛射","Finishing deliveries");
            if(T->bDeepSpace)
            {
                if(T->bMoving)return FWT("炮管抬升中","Elevating");
                if(T->Loads.ContainsByPredicate([](const FFWManifest& M){return M.bShot;}))return FWT("抛射中","Ejecting");
                if(!T->Loads.IsEmpty())return FWT("抛射蓄能中","Charging");
            }
            if(T->bMoving)return FWT("正在瞄准","Aiming");
            if(!T->Loads.IsEmpty())return FWT("运输中","In transit");
            if(T->BlockedCube)return FWT("入口需要力场包","Cube required");
            if(!T->bDeepSpace && !T->bNetworked && T->Stations.IsEmpty())return RouteText(EFWGate::NoTarget,false);
            if(T->Ready.IsEmpty())return FWT("等待力场包","Waiting for cubes");
            auto Best=EFWGate::NoTarget;
            for(auto K:T->Ready)if(auto* D=UFWPackage::FromPack(K))
            {Best=FMath::Max(Best,GateFor(T,D->Material));if(Best==EFWGate::Ready)break;}
            return RouteText(Best,T->bNetworked);
        }
        if(T->Receiver())
        {
            if(T->Filters.IsEmpty())return FWT("请选择接收材料","Select materials");
            if(T->Fluid() && !T->Compatible(T->Filters[0]))return RouteText(EFWGate::Conflict,false);
            if(T->Incoming)return T->AirborneMask?FWT("货物在途","In flight"):FWT("货物已预约","Reserved");
            if(!FWPlan::FreeSlots(T->Fluid(),T->Bins.Num(),T->Litres,T->Incoming))return FWT("满仓，等待出料","Waiting for output");
            if(T->bNetworked)
            {
                for(auto K:T->Filters)if(T->DemandGap(K)>0)return FWT("等待补货","Requesting cargo");
                return FWT("暂不缺整包","Stock covered");
            }
            return FWT("可以接收","Ready");
        }
        if(T->Ready.Num()>=FWPlan::ShellLimit)return FWT("等待输出","Output full");
        if(T->Sealing)return FWT("封装中","Packing");
        return FWT("等待原料","Waiting for input");
    }
    FString Context(AFWTerminal* T)
    {
        if(T->bLegacyStopped)return FWT("旧版废料专用炮已暂停。抛射范围已扩大到全部力场包，请重新选择运行方式。","Old waste-only launcher paused. Ejection now accepts every cube. Choose a mode to continue.");
        if(T->bDeepSpace)
        {
            if(T->FinishingDelivery())return FWT("已预约的包仍送往原站点，随后将抛射其余所有货包。","Reserved freight keeps its destination. All other cubes will be ejected afterwards.");
            return FWT("无需接收站，不产生优惠券。切回物流模式可退回未点火的货包。","No receiver or coupons. Switch to Logistics to recover unfired cubes.");
        }
        if(bBag)return FWT("可在背包和左侧货格之间拖动，双击快速转移一包。","Drag between your inventory and the grid, or double-click to move a cube.");
        if(T->bStop)
            return T->Receiver()?FWT("暂停期间不再接新单，原有预约仍会到达，出料保持畅通。","New orders are paused. Incoming cubes and output continue."):
                T->Launcher()?FWT("已暂停进料和新任务，已预约的货物继续送达。","New jobs and intake are paused. Reserved deliveries continue."):
                 FWT("进料和封装已暂停，成品可以继续送出。","Intake and packing are paused. Packed cubes can still leave.");
        if(T->Launcher())
        {
            if(T->BlockedCube)return FWT("入口只接收封好的力场包，当前被挡住的货物是 ","Only packed cubes are accepted. Inlet blocked by ")+NameOf(T->BlockedCube);
            if(bFlights)return FWT("已预约的货物会按原目的地送达，切换频道只影响新任务。","Changing channels does not reroute reserved shipments.");
            if(T->bNetworked)return FWT("按同频道库存缺口补货。预约量已从缺口扣除，缺口不足一整包时等待。","Same-channel orders include all reserved cubes. Dispatch requires room for one full cube.");
            return T->bPairs?FWT("优先向同一站派两包同种材料。只剩一包时立即发出。","Prefer two matching cubes per station. A single cube can depart immediately."):
                FWT("选择一个或多个接收站，按材料逐包轮转。满仓和离线站点自动跳过。","Choose one or more stations. Matching cargo rotates past full and offline receivers.");
        }
        if(T->Packer())return T->Fluid()?FWT("液体和气体都能封装。请保持管道只接入一种介质。","Pack liquid or gas. Connect one fluid at a time."):
            FWT("每种原料单独累积。满 50 件封装一包，由出口传送带送出。","Each material forms a cube at 50 items. The output belt takes sealed cubes.");
        if(T->Fluid())return FWT("换料前请等在途包到齐，排空储罐和管网。暂停后可以排空本机尾料。","Finish inbound deliveries and drain the tank and pipes before changing fluid.");
        if(T->bNetworked)return FWT("同频道自动补货，也接受指定投递。两者共用目标库存和 16 个货格。","Channel requests and direct deliveries share each material target and all 16 slots.");
        return FWT("再次选择材料可取消接收。四个出口共用库存，已预约的包仍会到达。","Click a selected material again to remove it. Four belt outputs share this inventory.");
    }
    int32 LastAirCount=INDEX_NONE,LastLoadCount=INDEX_NONE;
    void LauncherReadings(AFWTerminal* T)
    {
        int32 Held=0,InAir=0;
        for(auto& M:T->Loads){if(M.bShot)++InAir;else if(M.Disposing())++Held;}
        if(LastAirCount!=InAir || LastLoadCount!=T->Loads.Num())
        {
            LastAirCount=InAir;LastLoadCount=T->Loads.Num();
            if(!bBag)NextBook=0.;
        }
        auto Count=FString::Printf(TEXT("  %d / %d"),T->Ready.Num()+Held,FWPlan::ShellLimit);
        Put(StockInfo,FWT("输入缓冲仓","Input buffer")+Count,Light);
        if(Selected.Item)
        {
            auto* D=UFWPackage::FromPack(Selected.Item);
            if(D)Put(Detail,NameOf(D->Material),Orange);
        }
        else Put(Detail,(PanelChinese()?FString::Printf(TEXT("装填 %d   ·   在途 %d"),T->Loads.Num()-InAir,InAir):
                              FString::Printf(TEXT("%d loading   ·   %d flying"),T->Loads.Num()-InAir,InAir)),Muted);
        for(int32 I=0;I<2;++I)
        {
            const bool L=I==0;
            const auto* M=T->Loads.FindByPredicate([&](const FFWManifest& X){return X.bLeft==L && !X.bShot;});
            const auto* Flying=T->Loads.FindByPredicate([&](const FFWManifest& X){return X.bLeft==L && X.bShot;});
            const double Voltage=M?T->ChargeFor(L):0.;
            Bars[I]->Set(Voltage);
            Put(Track[I],L?FWT("左管","Left"):FWT("右管","Right"),Light);
            const auto* Active=M?M:Flying;
            FString Path=FWT("待机","Idle");
            if(Active)
                Path=NameOf(Active->Raw)+TEXT("   →   ")+(Active->Disposing()?FWT("深空","Deep space"):TitleOf(Active->Port.Get()));
            Put(Batch[I],Path,Active?White:Muted);
            Put(Percent[I],M?FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100.*Voltage)):Flying?FWT("在途","Flying"):TEXT("0%"),Active?Aqua:Muted);
        }
        EjectionReadings(T);
    }
    void EjectionReadings(AFWTerminal* T)
    {
        if(Record[0])
        {
            const FFWManifest* NextShot=nullptr;
            for(const auto& M:T->Loads)if(M.Disposing() && !M.bShot && (!NextShot || M.Age>NextShot->Age))NextShot=&M;
            const FString Timing=!T->Running()?FWT("等待供电","No power"):
                T->bStop?FWT("已暂停","Paused"):T->FinishingDelivery()?FWT("等待配送完成","Finishing deliveries"):
                NextShot?NameOf(NextShot->Raw)+FString::Printf(TEXT("    %.1f s"),FMath::Max(0.,-NextShot->Age)):
                T->Ready.IsEmpty()?FWT("等待力场包","Waiting for cubes"):FWT("等待装填","Loading");
            Put(ShotTime,Timing,NextShot?Rose:Muted);
            Put(Record[0],PerCube(false,T->OtherSolidCubes+T->UraniumCubes+T->PlutoniumCubes));
            Put(Record[1],PerCube(true,T->FluidCubes));
            for(int32 I=0;I<2;++I)
                Put(Record[2+I],FWT("近 60 秒   ","Last 60 s   ")+PerCube(I!=0,T->MinuteCubes(I!=0,true)),Light);
            Put(TargetSummary,FWT("其中铀废料  ","Uranium waste  ")+PerCube(false,T->UraniumCubes)
                    +FWT("     钚废料  ","     Plutonium waste  ")+PerCube(false,T->PlutoniumCubes),Muted);
        }
    }
    void ReceiverReadings(AFWTerminal* T)
    {
        const bool Pipe=T->Fluid();
        const int32 Filled=Pipe?T->FluidCells.Num():T->Bins.Num();
        const double Used=Pipe?double(T->Litres)/FWPlan::Tank:double(Filled)/FWPlan::Slots;
        Put(StockInfo,Pipe?FWT("储罐   ","Tank   ")+Units(T->Litres,true)+TEXT(" / 400 m³"):
             FWT("货格   ","Slots   ")+FString::Printf(TEXT("%d / %d"),Filled,FWPlan::Slots),Light);
        Put(Detail,Selected.Item?NameOf(Selected.Item):FWT("已预约  ","Reserved  ")+ByBox(T->Incoming),Selected.Item?Orange:T->Incoming?Aqua:Muted);
        Put(Track[0],FWT("已入库","Stored"),Light);
        Put(Batch[0],Units(T->StockCount(),Pipe)+FWT("     待收  ","     Expected  ")+PerCube(Pipe,T->Incoming),Muted);
        Put(Percent[0],FString::Printf(TEXT("%.0f%%"),Used*100.),Aqua);
        Bars[0]->Set(Used,double(T->Incoming)/FWPlan::Slots);
    }
    void PackerReadings(AFWTerminal* T)
    {
        const bool Pipe=T->Fluid();
        Put(StockInfo,FWT("成品缓冲仓","Output buffer")+FString::Printf(TEXT("   %d / %d"),T->Ready.Num(),FWPlan::ShellLimit),Light);
        Put(Detail,Selected.Item && UFWPackage::FromPack(Selected.Item)?NameOf(UFWPackage::FromPack(Selected.Item)->Material):
            FWT("每包  ","Per cube  ")+PerCube(Pipe),Selected.Item?Orange:Muted);
        Kind Focus=T->Sealing;int32 Best=0;
        if(!Focus)
        {
            if(Pipe){Focus=T->Liquid;Best=T->Litres;}
            else for(const auto& B:T->Bins)if(B.Units>Best){Best=B.Units;Focus=B.Kind;}
        }
        const int32 Size=Pipe?FWPlan::FluidBatch:FWPlan::SolidBatch;
        const double Fraction=T->Sealing?T->SealTime/FWPlan::Interval:FMath::Min(1.,double(Best)/Size);
        const FString Quantity=T->Sealing?PerCube(Pipe):Inventory(Best,Pipe)+TEXT(" / ")+PerCube(Pipe);
        const FString Key=FString::Printf(TEXT("%p"),Focus.Get())+Quantity;
        if(Key!=SmallKey)
        {
            SmallKey=Key;
            auto Row=SNew(SHorizontalBox);
            if(Focus)Row->AddSlot().AutoWidth().Padding(1,0,10,0)[Fixed(40,40,Picture(Focus))];
            Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(Focus?NameOf(Focus):FWT("等待原料","Waiting for input"),15,White,true)];
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Text(Quantity,14,Light)];
            ReserveInfo->SetContent(Row);
        }
        Put(Track[0],T->Sealing?FWT("正在封装","Sealing"):FWT("原料收集","Collecting"),Light);
        Put(Batch[0],FString());Put(Percent[0],FString::Printf(TEXT("%.0f%%"),Fraction*100.),Aqua);
        Bars[0]->Set(Fraction);
    }
    FLinearColor PrevBadge=FLinearColor::Transparent;
    void Refresh()
    {
        if(bMap){RefreshMap();return;}
        auto* T=Station.Get();if(!T || !Grid || !Pilot.IsValid())return;
        FScopeLock Guard(&T->Lock);
        RouteCache.Reset();FillGrid(T);
        if(T->Launcher())LauncherReadings(T);
        else if(T->Receiver())ReceiverReadings(T);
        else PackerReadings(T);
        UpdateBook(T);
        if(Velocity)
        {
            const int32 Items=T->MinuteCubes(false,T->bDeepSpace),Fluid=T->MinuteCubes(true,T->bDeepSpace);
            Put(Velocity,T->Launcher()?PairUnits(Items,Fluid):PerCube(T->Fluid(),T->Fluid()?Fluid:Items),
                Items+Fluid?White:Muted);
        }
        Put(Power,FString::Printf(TEXT("%d MW"),T->PowerMW()),White);
        const bool Waiting=T->Launcher() && !T->bDeepSpace && T->Loads.IsEmpty() &&
            ((T->Stations.IsEmpty() && !T->bNetworked) || (!T->Ready.IsEmpty() &&
            !T->Ready.ContainsByPredicate([&](Kind K){auto* D=UFWPackage::FromPack(K);return D && GateFor(T,D->Material)==EFWGate::Ready;})));
        const auto Color=!T->Running()?Rose:T->bStop || T->BlockedCube || Waiting?Orange:T->bDeepSpace?Rose:Leaf;
        Put(State,Activity(T),Color);
        if(Color!=PrevBadge)
        {Badge->SetContent(Dot(Color,11));PrevBadge=Color;}
        if(FPlatformTime::Seconds()>=HintUntil)
            Put(Message,Context(T),T->bDeepSpace?Rose:T->bLegacyStopped?Orange:Muted);
        else Put(Message,Hint,Orange);
    }
