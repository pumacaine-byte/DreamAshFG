using UnrealBuildTool;

public class DreamAsh : ModuleRules
{
	public DreamAsh(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		RuntimeDependencies.Add("$(ProjectDir)/ArtPipeline/WaltzWeightsV2.bin", StagedFileType.NonUFS);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ApplicationCore",
			"InputCore",
			"EnhancedInput",
			"Paper2D",
			"ProceduralMeshComponent",
			"UMG",
			"Slate",
			"SlateCore",
			"ImageWrapper",
			"RenderCore",
			"RHI"
		});

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("XInput.lib");
		}
	}
}
