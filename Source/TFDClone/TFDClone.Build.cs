// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TFDClone : ModuleRules
{
	public TFDClone(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"NetCore",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"Niagara",
			// GAS
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"DeveloperSettings",
			"NavigationSystem"
		});

		PublicIncludePaths.AddRange(new string[] {
			"TFDClone",
			// 템플릿 장르 예제 (참고용)
			"TFDClone/Legacy/Variant_Platforming",
			"TFDClone/Legacy/Variant_Platforming/Animation",
			"TFDClone/Legacy/Variant_Combat",
			"TFDClone/Legacy/Variant_Combat/AI",
			"TFDClone/Legacy/Variant_Combat/Animation",
			"TFDClone/Legacy/Variant_Combat/Gameplay",
			"TFDClone/Legacy/Variant_Combat/Interfaces",
			"TFDClone/Legacy/Variant_Combat/UI",
			"TFDClone/Legacy/Variant_SideScrolling",
			"TFDClone/Legacy/Variant_SideScrolling/AI",
			"TFDClone/Legacy/Variant_SideScrolling/Gameplay",
			"TFDClone/Legacy/Variant_SideScrolling/Interfaces",
			"TFDClone/Legacy/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
