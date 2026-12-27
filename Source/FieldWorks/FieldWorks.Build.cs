using UnrealBuildTool;
public class FieldWorks : ModuleRules
{
    public FieldWorks(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivatePCHHeaderFile = "Private/FieldWorksPCH.h";
        MinFilesUsingPrecompiledHeaderOverride = 1;
        PublicDependencyModuleNames.AddRange(new [] {"Core","CoreUObject","Engine","FactoryGame","SML"});
        PrivateDependencyModuleNames.AddRange(new [] {"Slate","SlateCore","InputCore","UMG","AssetRegistry","RenderCore","RHI","DeveloperSettings","AbstractInstance","NetCore"});
    }
}
