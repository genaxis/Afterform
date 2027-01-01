using UnrealBuildTool;

public class Afterform : ModuleRules
{
	public Afterform(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Every .cpp file is compiled on its own. The test files (Private/Tests) each keep helpers of the same names in their
		// own namespace and open it with "using namespace": glued into one unit they clash ("ambiguous call").
		// Until 2026-11-14 the build tool compiled them one by one by itself (every file of the Perforce workspace is writable);
		// since the move the backup copy's .git lies next to the project, the build tool follows it and glues unchanged files.
		bUseUnity = false;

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
			"ApplicationCore",
			"AssetRegistry",
			"RHI"
		});

		// Editor-only: Play In Editor automation tests and imported art checks (Private/Tests).
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[]
			{
				"UnrealEd",
				"MeshDescription",
				"StaticMeshDescription",
				"RHI"
			});
		}
	}
}
