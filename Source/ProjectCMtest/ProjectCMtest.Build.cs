// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ProjectCMtest : ModuleRules
{
	public ProjectCMtest(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"ProjectCMtest",
			"ProjectCMtest/Variant_Platforming",
			"ProjectCMtest/Variant_Platforming/Animation",
			"ProjectCMtest/Variant_Combat",
			"ProjectCMtest/Variant_Combat/AI",
			"ProjectCMtest/Variant_Combat/Animation",
			"ProjectCMtest/Variant_Combat/Gameplay",
			"ProjectCMtest/Variant_Combat/Interfaces",
			"ProjectCMtest/Variant_Combat/UI",
			"ProjectCMtest/Variant_SideScrolling",
			"ProjectCMtest/Variant_SideScrolling/AI",
			"ProjectCMtest/Variant_SideScrolling/Gameplay",
			"ProjectCMtest/Variant_SideScrolling/Interfaces",
			"ProjectCMtest/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
