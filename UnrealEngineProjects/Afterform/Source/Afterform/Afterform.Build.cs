using UnrealBuildTool;

public class Afterform : ModuleRules
{
	public Afterform(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"AIModule",
			"NavigationSystem",
			"NetCore",
			"UMG",
			"ProceduralMeshComponent"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Slate",
			"SlateCore",
			"CoreOnline",
			"EngineSettings",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"Sockets",
			"ApplicationCore"
		});

		// Editor-only: Play In Editor automation tests and imported art checks (Private/Tests).
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[]
			{
				"UnrealEd",
				"AssetRegistry",
				"MeshDescription",
				"StaticMeshDescription",
				"RHI"
			});
		}
	}
}
