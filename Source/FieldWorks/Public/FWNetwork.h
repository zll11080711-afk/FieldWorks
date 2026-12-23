#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FWNetwork.generated.h"

class AFWTerminal;
class AFGBuildableConveyorBase;
class UFGItemDescriptor;
class UStaticMeshComponent;
UCLASS()
class FIELDWORKS_API UFWNetwork : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual TStatId GetStatId()const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type)const override;
    virtual void Tick(float Delta) override;
    void Join(AFWTerminal* Terminal);
    void Leave(AFWTerminal* Terminal);
    TArray<TWeakObjectPtr<AFWTerminal>> Members;
    void MarkRoutesDirty(){bReindex=true;}
    const TArray<TWeakObjectPtr<AFWTerminal>>* ChannelPorts(int32 Id);
private:
    friend struct FFWTest;
    bool bReindex=true;
    TMap<int32,TArray<TWeakObjectPtr<AFWTerminal>>> Channels;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> BeltArt;
    TArray<TWeakObjectPtr<AFGBuildableConveyorBase>> Belts;
    TArray<TSubclassOf<UFGItemDescriptor>> LastItem;
    TArray<FTransform> Inner;
    float Scan=0.f;
    void ShowBelts(float Dt,const FVector& Eye);
    int32 Priority=0;
    double Delay=.5;
    double Clock=0.;
    double Integrator=0.;
    double PrimeDelay=0.;
    double VisualDelay=0.;
    void Step(double Dt);
    void Recount();
};
