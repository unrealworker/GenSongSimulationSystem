using System.IO;
using UnrealBuildTool;

public class GSDTToolsPlgin : ModuleRules
{
	public GSDTToolsPlgin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "AGVMap"),
			Path.Combine(ModuleDirectory, "AGVMap", "Public"),
			Path.Combine(ModuleDirectory, "GSDispathing", "Public"),
			Path.Combine(ModuleDirectory, "HTTPRequest", "Public"),
			Path.Combine(ModuleDirectory, "JsonParser", "Public"),
			Path.Combine(ModuleDirectory, "MQTTClient", "Public"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording", "Public")
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "AGVMap"),
			Path.Combine(ModuleDirectory, "AGVMap", "Private"),
			Path.Combine(ModuleDirectory, "GSDispathing", "Private"),
			Path.Combine(ModuleDirectory, "HTTPRequest", "Private"),
			Path.Combine(ModuleDirectory, "JsonParser", "Private"),
			Path.Combine(ModuleDirectory, "MQTTClient", "Private"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording"),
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
			"JsonUtilities",
			"MovieSceneCapture",
			"Networking",
			"Slate",
			"SlateCore",
			"Sockets"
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
