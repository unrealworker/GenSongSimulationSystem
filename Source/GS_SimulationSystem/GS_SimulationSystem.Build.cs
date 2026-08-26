// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GS_SimulationSystem : ModuleRules
{
	public GS_SimulationSystem(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "SmartWarehousePlatform", "SmartAGVPlatform", "Slate", "SlateCore", "UMG", "DeveloperSettings" });

		PrivateDependencyModuleNames.AddRange(new string[] { "ImageCore", "ImageWrapper", "Json", "JsonUtilities" });

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[] { "Ole32.lib", "Shell32.lib" });
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
