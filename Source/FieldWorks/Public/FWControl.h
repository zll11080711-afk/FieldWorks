#pragma once
#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "Module/GameInstanceModule.h"
#include "FWControl.generated.h"

class AFWTerminal;
class UFGItemDescriptor;

UENUM()
enum class EFWOrder : uint8
{
    Rename, Pause, Space, Policy, Channel, Pair, Route, Filter, Demand,
    Load, TakeCube, TakeStock, Drain
};

// Terminals never transfer ownership to the person looking at the panel.
// One ordered stream per controller handles all five building types.
UCLASS()
class FIELDWORKS_API UFWControl final : public UFGRemoteCallObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool bReady=true;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    UFUNCTION(Server,Reliable) void ServerOrder(AFWTerminal* Terminal,EFWOrder Action,int32 Value,
        TSubclassOf<UFGItemDescriptor> Item,AFWTerminal* Destination,const FString& Name);
    UFUNCTION(Client,Reliable) void ClientResult(AFWTerminal* Terminal,EFWOrder Action,bool bSuccess);
    // Keep the local terminal and the remote subject separate; neither is client-owned.
    UFUNCTION(Server,Reliable) void ServerDispatch(AFWTerminal* Desk,AFWTerminal* Subject,EFWOrder Action,int32 Value,
        TSubclassOf<UFGItemDescriptor> Item,AFWTerminal* Destination,const FString& Name);
    UFUNCTION(Client,Reliable) void ClientDispatch(AFWTerminal* Desk,AFWTerminal* Subject,EFWOrder Action,bool bSuccess);
private:
    bool AcceptRequest(AFWTerminal* Local);
    double LastRequest=0.,Credit=32.;
};
UCLASS()
class FIELDWORKS_API UFWInstance final : public UGameInstanceModule
{
    GENERATED_BODY()
public:
    UFWInstance();
};
