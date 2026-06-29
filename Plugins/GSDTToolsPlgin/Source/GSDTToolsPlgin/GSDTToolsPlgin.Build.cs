using System.IO;
using UnrealBuildTool;

public class GSDTToolsPlgin : ModuleRules
{
	public GSDTToolsPlgin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "4_0Dispathing", "Component"),
			Path.Combine(ModuleDirectory, "4_0Dispathing", "Public"),
			Path.Combine(ModuleDirectory, "AGVMap"),
			Path.Combine(ModuleDirectory, "AGVMap", "Public"),
			Path.Combine(ModuleDirectory, "GSDispathing", "Public"),
			Path.Combine(ModuleDirectory, "HTTPRequest", "Public"),
			Path.Combine(ModuleDirectory, "JsonParser", "Public"),
			Path.Combine(ModuleDirectory, "MQTTClient", "Public"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording", "Public"),
			Path.Combine(ModuleDirectory, "WCSDispathing", "Public")
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "4_0Dispathing", "Component"),
			Path.Combine(ModuleDirectory, "4_0Dispathing", "Private"),
			Path.Combine(ModuleDirectory, "AGVMap"),
			Path.Combine(ModuleDirectory, "AGVMap", "Private"),
			Path.Combine(ModuleDirectory, "GSDispathing", "Private"),
			Path.Combine(ModuleDirectory, "HTTPRequest", "Private"),
			Path.Combine(ModuleDirectory, "JsonParser", "Private"),
			Path.Combine(ModuleDirectory, "MQTTClient", "Private"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording"),
			Path.Combine(ModuleDirectory, "ScreenShotAndRecording", "Private"),
			Path.Combine(ModuleDirectory, "WCSDispathing", "Private")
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
			"Projects",
			"Slate",
			"SlateCore",
			"Sockets"
		});

		string DispatchWorkerRuntimeDir = Path.Combine(ModuleDirectory, "4_0Dispathing", "Runtime", "DispatchLocalWorker");
		if (Directory.Exists(DispatchWorkerRuntimeDir))
		{
			foreach (string RuntimeFile in Directory.GetFiles(DispatchWorkerRuntimeDir, "*", SearchOption.AllDirectories))
			{
				RuntimeDependencies.Add(RuntimeFile);
			}
		}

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
