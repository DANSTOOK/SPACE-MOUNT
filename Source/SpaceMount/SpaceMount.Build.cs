using UnrealBuildTool;

public class SpaceMount : ModuleRules
{
	public SpaceMount(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"GameplayTasks",
			"NavigationSystem",
			// El catalogo de items se construye preguntando al registro de assets
			"AssetRegistry",
			// UMG: el widget flotante de vida y alerta que cuelga del enemigo
			"UMG",
			// Slate: el umbral de arrastre del inventario solo se toca desde aqui
			"Slate",
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] { "SpaceMount" });
	}
}
