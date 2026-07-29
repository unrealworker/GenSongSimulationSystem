// Copyright 2024 RLoris

using UnrealBuildTool;

public class HttpHelper : ModuleRules
{
	public HttpHelper(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"HTTP",
				"Networking",
				"Sockets",
				"WebSockets"
			}
		);
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore"	
			}
		);
	}
}
