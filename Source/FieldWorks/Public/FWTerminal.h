#pragma once
#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGInventoryComponent.h"
#include "FWPackage.h"
#include "FWPlan.h"
#include "FWControl.h"
#include "FWTerminal.generated.h"

class AFWTerminal;
class UFWNetwork;
class SFWPanel;
class UPointLightComponent;
class UAudioComponent;
struct FFWVoice
{
    TWeakObjectPtr<UAudioComponent> Output;
    double EndAt=0.;
    bool Motor=false;
};
class UMaterialInstanceDynamic;
class UFGPowerConnectionComponent;
class UFGFactoryConnectionComponent;
class UFGPipeConnectionFactory;

// Ordered by proximity to a usable destination for mixed-route feedback.
enum class EFWGate : uint8 { NoTarget, WrongKind, Offline, Conflict, Full, Satisfied, Ready };

UENUM()
enum class EFWModel : uint8 { SolidPacker,FluidPacker,Launcher,SolidReceiver,FluidReceiver };

USTRUCT()
struct FIELDWORKS_API FFWBatch
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Kind;
    UPROPERTY(SaveGame) int32 Units=0;
    UPROPERTY(SaveGame) int32 Slot=0;
};
// Value zero is critical for manifests saved by versions before 0.2.3.
UENUM()
enum class EFWFlightTask : uint8 { Delivery=0, WasteDisposal=1, Ejection=2 };

USTRUCT()
struct FIELDWORKS_API FFWManifest
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) EFWFlightTask Task=EFWFlightTask::Delivery;
    bool Disposing()const{return Task==EFWFlightTask::WasteDisposal || Task==EFWFlightTask::Ejection;}
    FVector PositionAt(double Seconds)const
    {
        return Disposing()?Start+Direction*FWPlan::EscapeRange(Seconds):FWPlan::Flight(Start,Direction,End,Seconds,Duration);
    }
    UPROPERTY(SaveGame) TObjectPtr<AFWTerminal> Port;
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Raw;
    UPROPERTY(SaveGame) double Age=0.;
    UPROPERTY(SaveGame) bool bShot=false;
    UPROPERTY(SaveGame) bool bLeft=false;
    // Keep one continuous winding across the +/-180 deg seam while the cube
    // leaves the fixed lift and aligns with the moving cradle.
    UPROPERTY(SaveGame) bool bHasHeading=false;
    UPROPERTY(SaveGame) double EntryHeading=0.;
    UPROPERTY(SaveGame) double Duration=0.;
    UPROPERTY(SaveGame) FVector Start=FVector::ZeroVector;
    UPROPERTY(SaveGame) FVector Direction=FVector::ForwardVector;
    UPROPERTY(SaveGame) FVector End=FVector::ZeroVector;
    UPROPERTY(SaveGame) int32 Slot=-1;
};
USTRUCT()
struct FIELDWORKS_API FFWDemand
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Kind;
    UPROPERTY(SaveGame) int32 Cubes=4;
};
struct FFWRateSample
{
    double Time=0.;
    bool bFluid=false;
    bool bEjected=false;
};
USTRUCT()
struct FIELDWORKS_API FFWCursor
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Kind;
    UPROPERTY(SaveGame) TObjectPtr<AFWTerminal> Previous;
    UPROPERTY(SaveGame) bool bPartner=false;
};
USTRUCT()
struct FIELDWORKS_API FFWModelPart
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Core;
    UPROPERTY() TSubclassOf<UFGItemDescriptor> Kind;
};
// Separate wire state from SaveGame and factory worker data. The server
// samples it under Lock, and UE replicates only changes to the properties.
USTRUCT()
struct FFWTerminalView
{
    GENERATED_BODY()
    UPROPERTY() FString Name;
    UPROPERTY() int32 Number=0;
    UPROPERTY() int32 Channel=0;
    UPROPERTY() bool bNetworked=false;
    UPROPERTY() bool bStop=false;
    UPROPERTY() bool bPairs=false;
    UPROPERTY() bool bDeepSpace=false;
    UPROPERTY() bool bLegacyStopped=false;
    UPROPERTY() bool bRunning=false;
    UPROPERTY() bool bMoving=false;
    UPROPERTY() TArray<TObjectPtr<AFWTerminal>> Stations;
    UPROPERTY() TArray<TSubclassOf<UFGItemDescriptor>> Filters;
    UPROPERTY() TArray<FFWDemand> Demands;
    UPROPERTY() TArray<FFWBatch> Bins;
    UPROPERTY() TArray<int32> FluidCells;
    UPROPERTY() TArray<TSubclassOf<UFGItemDescriptor>> IncomingAt;
    UPROPERTY() uint32 AirborneMask=0;
    UPROPERTY() TArray<TSubclassOf<UFGItemDescriptor>> Ready;
    UPROPERTY() TArray<FFWManifest> Loads;
    UPROPERTY() TSubclassOf<UFGItemDescriptor> BlockedCube;
    UPROPERTY() TSubclassOf<UFGItemDescriptor> Liquid;
    UPROPERTY() TSubclassOf<UFGItemDescriptor> Sealing;
    UPROPERTY() int32 Litres=0;
    UPROPERTY() int64 Uranium=0;
    UPROPERTY() int64 Plutonium=0;
    UPROPERTY() int64 Others=0;
    UPROPERTY() int64 Fluids=0;
    UPROPERTY() int32 Rate[4]={};
    UPROPERTY() float SealTime=0.f;
    UPROPERTY() float LiftClock=0.f;
    UPROPERTY() float NextFeed=0.f;
    UPROPERTY() float Bearing=90.f;
    UPROPERTY() float Elevation=18.f;
    UPROPERTY() float GunHold=0.f;
    UPROPERTY() float LeftHold=0.f;
    UPROPERTY() float RightHold=0.f;
    UPROPERTY() float OpenLeft=5.f;
    UPROPERTY() float OpenRight=5.f;
    UPROPERTY() float SlewTime=0.f;
    UPROPERTY() float SlewDuration=0.f;
    UPROPERTY() float StartYaw=0.f;
    UPROPERTY() float StartPitch=0.f;
    UPROPERTY() float EndYaw=0.f;
    UPROPERTY() float EndPitch=0.f;
};
UCLASS(Abstract,NotBlueprintable)
class FIELDWORKS_API AFWTerminal : public AFGBuildableFactory
{
    GENERATED_BODY()
public:
    AFWTerminal();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    void Setup(EFWModel Kind);
    void PrepareModels();
    virtual void PreRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Factory_Tick(float DeltaSeconds) override;
    virtual bool Factory_PeekOutput_Implementation(const UFGFactoryConnectionComponent* Port,TArray<FInventoryItem>& Items,TSubclassOf<UFGItemDescriptor> Filter) const override;
    virtual bool Factory_GrabOutput_Implementation(UFGFactoryConnectionComponent* Port,FInventoryItem& Item,float& Offset,TSubclassOf<UFGItemDescriptor> Filter) override;
    virtual bool CanProduce_Implementation() const override;
    virtual bool CanDismantle_Implementation() const override;
    virtual void GetDismantleInventoryReturns(TArray<FInventoryStack>& Refund) const override;
    virtual void UpdateUseState_Implementation(AFGCharacterPlayer* Player,const FVector& Point,UPrimitiveComponent* Hit,FUseState& State) override;
    virtual FText GetLookAtDecription_Implementation(AFGCharacterPlayer* Player,const FUseState& State) const override;
    virtual bool IsUseable_Implementation() const override {return true;}
    virtual void OnUse_Implementation(AFGCharacterPlayer* Player,const FUseState& State) override;
    bool Packer()const{return Type==EFWModel::SolidPacker || Type==EFWModel::FluidPacker;}
    bool Launcher()const{return Type==EFWModel::Launcher;}
    bool Receiver()const{return Type==EFWModel::SolidReceiver || Type==EFWModel::FluidReceiver;}
    bool Fluid()const{return Type==EFWModel::FluidReceiver || Type==EFWModel::FluidPacker;}
    bool Running()const;
    FString Code()const;
    FString Label()const;
    int32 PowerMW()const;
    int32 StockCount()const;
    void OpenPanel(AFGCharacterPlayer* Player);
    void ClosePanel();
    void RefreshArt(double Time,bool Near,const FVector& Eye);
    FWPlan::Aim AimNow()const;
private:
    friend class UFWNetwork;
    friend class UFWControl;
    UPROPERTY(ReplicatedUsing=OnRep_View) FFWTerminalView View;
    UFUNCTION() void OnRep_View();
    double NextSample=0.,ElapsedView=0.;
    void PublishView(bool bForce=false);
    void AdvanceView(double Dt);
    bool Request(AFGCharacterPlayer* P,EFWOrder Action,int32 Value=0,FWItem Item=nullptr,AFWTerminal* Destination=nullptr,const FString& Name=FString());
    bool ExecuteOrder(AFGCharacterPlayer* P,EFWOrder Action,int32 Value,FWItem Item,AFWTerminal* Destination,const FString& Name,AFWTerminal* Desk=nullptr);
    bool SendDispatch(AFGCharacterPlayer* P,AFWTerminal* Subject,EFWOrder Action,int32 Value,FWItem Item,AFWTerminal* Destination,const FString& Name);
    void ReportDispatch(AFWTerminal* Subject,EFWOrder Action,bool bSuccess);
    void ReportOrder(EFWOrder Action,bool bSuccess);
    void DirtyPanel();
    friend class SFWPanel;
    friend struct FFWTest;
    UPROPERTY() EFWModel Type=EFWModel::SolidPacker;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Chassis;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PowerFoot;
    UPROPERTY() TObjectPtr<UFGPowerConnectionComponent> Cable;
    UPROPERTY() TObjectPtr<UFGInventoryComponent> InterfaceBin;
    UPROPERTY() TObjectPtr<UFGFactoryConnectionComponent> Inlet;
    UPROPERTY() TArray<TObjectPtr<UFGFactoryConnectionComponent>> Outlets;
    UPROPERTY() TArray<TObjectPtr<UFGPipeConnectionFactory>> Pipes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Housings;
    UPROPERTY(SaveGame) FString StationName;
    UPROPERTY(SaveGame) int32 StationNumber=0;
    UPROPERTY(SaveGame) bool bNetworked=false;
    UPROPERTY(SaveGame) int32 Channel=0;
    UPROPERTY(SaveGame) TArray<FFWDemand> Demands;
    // Transient: rebuilt from the single owner of each manifest on load.
    TMap<FWItem,int32> Booked;
    FWItem IncomingAt[FWPlan::Slots];
    double ReviewAfter=0.;
    double RateClock=0.;
    TArray<FFWRateSample> Minute;
    void Meter(bool bPipe,bool bEjected=false);
    int32 MinuteCubes(bool bPipe,bool bEjected=false)const;
    void SetNetwork(bool Active,int32 Id);
    int32 StockOf(FWItem Raw)const;
    int32 TargetCubes(FWItem Raw)const;
    void SetTarget(FWItem Raw,int32 Packages);
    int32 DemandGap(FWItem Raw)const;
    bool AutoSchedule();
    int32 CommitTo(AFWTerminal* Port,FWItem Shell,int32 Count);
    void Book(FWItem Raw,int32 Slot,bool bFlying=false);
    void Release(FWItem Raw,int32 Slot);
    bool FinishingDelivery()const;
    bool UniversalTask(const FFWManifest& M)const;
    UPROPERTY(SaveGame) bool bStop=false;
    UPROPERTY(SaveGame) bool bPairs=false;
    UPROPERTY(SaveGame) bool bNextLeft=true;
    UPROPERTY(SaveGame) bool bDeepSpace=false;
    // An old waste-only machine must never start deleting non-waste just by loading a save.
    UPROPERTY(SaveGame) bool bUniversalEjection=false;
    UPROPERTY(SaveGame) bool bLegacyStopped=false;
    UPROPERTY(SaveGame) bool bReturning=false;
    UPROPERTY(SaveGame) double ReturnPitch=18.;
    UPROPERTY(SaveGame) int64 UraniumCubes=0;
    UPROPERTY(SaveGame) int64 PlutoniumCubes=0;
    UPROPERTY(SaveGame) int64 OtherSolidCubes=0;
    UPROPERTY(SaveGame) int64 FluidCubes=0;
    UPROPERTY(Transient) TSubclassOf<UFGItemDescriptor> BlockedCube;
    UPROPERTY(SaveGame) TArray<TObjectPtr<AFWTerminal>> Stations;
    UPROPERTY(SaveGame) TArray<FFWCursor> Cursors;
    UPROPERTY(SaveGame) TArray<TSubclassOf<UFGItemDescriptor>> Filters;
    // Raw feed counts for the solid packer, physical batch slots for the solid receiver.
    UPROPERTY(SaveGame) TArray<FFWBatch> Bins;
    // Receiver liquid mass is metered in litres. These slots are visual identities only.
    UPROPERTY(SaveGame) TArray<int32> FluidCells;
    UPROPERTY(SaveGame) int32 Litres=0;
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Liquid;
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Sealing;
    UPROPERTY(SaveGame) double SealTime=0.;
    // Ready entries are package descriptor classes. Manifest entries retain the original class.
    UPROPERTY(SaveGame) TArray<TSubclassOf<UFGItemDescriptor>> Ready;
    UPROPERTY(SaveGame) TArray<FFWManifest> Loads;
    UPROPERTY(SaveGame) double NextFeed=0.;
    UPROPERTY(SaveGame) double LiftClock=0.;
    UPROPERTY(SaveGame) double GunHold=0.;
    UPROPERTY(SaveGame) double LeftHold=0.;
    UPROPERTY(SaveGame) double RightHold=0.;
    UPROPERTY(SaveGame) double Bearing=90.;
    UPROPERTY(SaveGame) double Elevation=18.;
    UPROPERTY(SaveGame) double OpenLeft=5.;
    UPROPERTY(SaveGame) double OpenRight=5.;
    UPROPERTY() TMap<FName,TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY() TMap<FName,FString> PartModels;
    UPROPERTY(Transient) TArray<FFWModelPart> Cases;
    // Reuse at most two small banks of emissive meshes. They are never serialized.
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Bursts;
    void UpdateEffects(double Time,bool Near,const FVector& Eye);
    void UpdateAudio(double Time,bool Near,const FVector& Eye);
    void StopAudio();
    TArray<FFWVoice> Voices;
    bool bHadAudio=false;
    bool bHadMotion=false;
    double LastAge[2]={5.,5.};
    double LastCharge[2]={0.,0.};
    double LastSlew=0.;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> TaskLight;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> BreechLight;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BankL;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BankR;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> PulseL;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> PulseR;
    double ChargeFor(bool Left,bool Mechanical=false) const;
    bool CanQueueCube()const;
    static bool WasteCube(FWItem Package);
    static bool WasteCargo(FWItem Raw);
    bool SwitchSpace(bool Enable);
    void ApplyPowerMode();
    bool QueueEjection();
    void SlewTo(const FWPlan::Aim& Target,double Dt);
    void LightBay(const FVector& Eye);
    int32 Incoming=0;
    uint32 ReservedMask=0,AirborneMask=0;
    FWItem IncomingType;
    int32 NextPipe=0;
    TAtomic<bool> bReady{false};
    bool bMoving=false;
    double SlewTime=0.;
    double SlewDuration=0.;
    FWPlan::Aim Origin,Goal;
    mutable FCriticalSection Lock;
    TSharedPtr<SFWPanel> Panel;
    bool bNear=true;
    TAtomic<bool> bPrime{false};
    void Prime();
    bool Compatible(FWItem What)const;
    bool SwitchFilter(FWItem What);
    void Feed();
    void Operate(double Dt);
    FWItem Output(FWItem Filter,int32& Slot)const;
    EFWGate Intake(FWItem What,int32& Free)const;
    EFWGate RouteFor(FWItem What)const;
    int32 Capacity(FWItem What)const;
    int32 Reserve(FWItem What);
    bool Unpack(const FFWManifest& M);
    bool Schedule();
    void ChangePairMode();
    bool MoveToPlayer(UFGInventoryComponent* Bag,FWItem Kind,bool Package,int32 Slot=INDEX_NONE);
    bool LoadFromPlayer(UFGInventoryComponent* Bag,FWItem Exact=nullptr);
    bool DrainRemainder();
    void Run(double Dt);
    void StepAim(double Dt,const FFWManifest& Next);
    bool Launch(FFWManifest& M);
    void SetAim(const FWPlan::Aim& A);
    void MakeParts();
    void LoadParts();
    void MoveParts(double Time);
    void Show(int32 Index,FWItem Raw,bool Boxed,const FVector& Local,const FRotator& Rot);
};
UCLASS()
class FIELDWORKS_API AFWSolidPacker : public AFWTerminal
{
    GENERATED_BODY()
public:
    AFWSolidPacker();
};
UCLASS()
class FIELDWORKS_API AFWFluidPacker : public AFWTerminal
{
    GENERATED_BODY()
public:
    AFWFluidPacker();
};
UCLASS()
class FIELDWORKS_API AFWLauncher : public AFWTerminal
{
    GENERATED_BODY()
public:
    AFWLauncher();
};
UCLASS()
class FIELDWORKS_API AFWSolidReceiver : public AFWTerminal
{
    GENERATED_BODY()
public:
    AFWSolidReceiver();
};
UCLASS()
class FIELDWORKS_API AFWFluidReceiver : public AFWTerminal
{
    GENERATED_BODY()
public:
    AFWFluidReceiver();
};
