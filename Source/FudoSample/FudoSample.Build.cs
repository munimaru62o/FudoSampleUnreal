// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class FudoSample : ModuleRules
{
	public FudoSample(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// The core's headers reject NaN with comparisons, which the default of game builds may remove
		FPSemantics = FPSemanticsMode.Precise;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		// Files in a subfolder include the headers of this module from its root, e.g. "Setup/FudoSampleTerrainBox.h"
		PrivateIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.Add("FudoRuntime");
		// For reading the cells of the terrain from the core (Game/FudoSampleTerrainSurface.cpp)
		PrivateDependencyModuleNames.Add("FudoEngine");
		// For the meshes of the water and the terrain (Game/FudoSampleWaterSurface.cpp, Game/FudoSampleTerrainSurface.cpp)
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
		// FudoDebug is left out of shipping builds, so the code that uses it is also left out there (UE_BUILD_SHIPPING)
		if (Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			PrivateDependencyModuleNames.Add("FudoDebug");
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
