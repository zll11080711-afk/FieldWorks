#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

namespace FieldWorks
{
// Descriptor CDOs are native and can live in DisregardForGC. Their UPROPERTY
// assignments alone do not retain the cooked classes and images loaded later.
// Retain assets, never actors/worlds. The same registry is reused after travel.
inline void KeepDescriptorAsset(UObject* Asset)
{
    check(IsInGameThread());
    static TMap<UObject*,TStrongObjectPtr<UObject>> Registry;
    if(Asset&&!Registry.Contains(Asset))Registry.Add(Asset,TStrongObjectPtr<UObject>(Asset));
}

// Build-menu and hologram assets are assigned after native defaults are created.
// Hold these few shared assets through map loading and garbage collection.
template<class T>
T* BuildAsset(const FString& Folder,const FString& Name)
{
    static TMap<FString,TStrongObjectPtr<T>> Kept;
    const FString Key=Folder+Name;
    auto& Entry=Kept.FindOrAdd(Key);
    if(!Entry.IsValid()) Entry.Reset(LoadObject<T>(nullptr,*(Key+TEXT(".")+Name)));
    return Entry.Get();
}
}

