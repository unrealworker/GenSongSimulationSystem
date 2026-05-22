using System.IO;
using UnrealBuildTool;

public class GSDTToolsPlgin : ModuleRules
{
	public GSDTToolsPlgin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "GSDispathing", "Public"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording", "Public")
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "GSDispathing", "Private"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording", "Private")
		});

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AudioMixer",
			"HTTP",
			"ImageWrapper",
			"Json",
			"MovieSceneCapture",
			"Slate",
			"SlateCore"
		});

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[]
			{
				"mfplat.lib",
				"mfuuid.lib",
				"Mfreadwrite.lib"
			});

			PublicDelayLoadDLLs.AddRange(new string[]
			{
				"mfplat.dll",
				"mfuuid.dll",
				"Mfreadwrite.dll"
			});
		}

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
