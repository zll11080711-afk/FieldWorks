#pragma once
#include "Modules/ModuleManager.h"
#include "FGConveyorChainSubsystem.h"
#include "FWKinds.h"

class FFieldWorksModule : public FDefaultModuleImpl
{
public:
    virtual void StartupModule() override
    {
        // Native UClasses have no blueprint asset tags. Use the game's descriptor
        // extension point, before either the chain or the renderer freezes its list.
        Additional=AFGConveyorChainSubsystem::GetAdditionalItemDescriptors.AddStatic(&AppendPackages);
    }
    virtual void ShutdownModule() override
    {
        AFGConveyorChainSubsystem::GetAdditionalItemDescriptors.Remove(Additional);
    }
private:
    FDelegateHandle Additional;
    static void AppendPackages(UWorld*,TSet<TSubclassOf<UFGItemDescriptor>>& Result)
    {
        auto Bind=[&Result](UClass* Packet,const TCHAR*){Result.Add(Packet);};
        #include "FWCatalog.inl"
    }
};
