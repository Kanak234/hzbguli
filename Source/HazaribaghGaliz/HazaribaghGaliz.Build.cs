using UnrealBuildTool;

public class HazaribaghGaliz : ModuleRules
{
	public HazaribaghGaliz(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"ChaosVehicles",
			"PhysicsCore",
			"Chaos",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"MassEntity",
			"MassCommon",
			"MassCrowd",
			"MassActors",
			"LidarPointCloudRuntime",
			"ProceduralMeshComponent",
			"HTTP",
			"Json",
			"JsonUtilities",
			"AudioMixer"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"RenderCore",
			"RHI",
			"ImageWrapper"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"UnrealEd",
				"AssetTools",
				"AssetRegistry",
				"MeshDescription",
				"StaticMeshDescription",
				"PhysicsUtilities",
				"LidarPointCloudEditor"
			});
		}
	}
}
