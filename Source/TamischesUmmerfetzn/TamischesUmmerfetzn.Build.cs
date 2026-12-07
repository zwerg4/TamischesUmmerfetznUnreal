using UnrealBuildTool;

public class TamischesUmmerfetzn : ModuleRules
{
	public TamischesUmmerfetzn(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore",
			"UMG", "Slate", "SlateCore", "HTTP", "Json", "JsonUtilities", "ProceduralMeshComponent", "ChaosVehicles", "PhysicsCore", "DeveloperSettings", "Landscape"
		});
	}
}
