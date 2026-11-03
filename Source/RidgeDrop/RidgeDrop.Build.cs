using UnrealBuildTool;

public class RidgeDrop : ModuleRules
{
	public RidgeDrop(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"PhysicsCore",
			"Chaos",
			// Generated meshes: the wheel's rim and tyre rings.
			"ProceduralMeshComponent",
			// Finding the imported reference model's parts.
			"AssetRegistry",
			// Building the chain plates' figure-8 meshes in code.
			"MeshDescription",
			"StaticMeshDescription"
		});

		// The automatic tests drive Play-In-Editor, which lives in the editor-only UnrealEd module.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
