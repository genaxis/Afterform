using UnrealBuildTool;

public class VoxCrafter : ModuleRules
{
    public VoxCrafter(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "UnrealEd",
            "UndoHistoryEditor",
            "Projects",
            "EditorFramework",
            "LevelEditor",
            "InteractiveToolsFramework",
            "EditorInteractiveToolsFramework",
            "InputCore",
            "Slate",
            "SlateCore",
            "AppFramework",
            "ToolMenus",
            "PropertyEditor",
            "DesktopPlatform",

            "AssetRegistry",
            "AssetDefinition",
            "AssetTools",
            "ContentBrowser",
            "MaterialEditor",

            "GeometryCore",
            "GeometryFramework",
            "MeshConversion",
            "MeshConversionEngineTypes",
            "MeshDescription",
            "StaticMeshDescription",
            "SkeletalMeshDescription",
            "AnimationCore",
            "MeshBuilder",
            "MeshUtilities",
            "SkeletalMeshUtilitiesCommon",
            "PhysicsCore",
            "RenderCore",
            "RHI",

            "Json",
            "JsonUtilities"
        });
    }
}
