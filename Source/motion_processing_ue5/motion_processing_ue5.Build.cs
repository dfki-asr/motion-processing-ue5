//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)


using UnrealBuildTool;

public class motion_processing_ue5 : ModuleRules
{
	public motion_processing_ue5(ReadOnlyTargetRules Target) : base(Target)
	{
        //PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        PCHUsage = ModuleRules.PCHUsageMode.NoPCHs;
        // Nor Optimization, since intrinsics clash with those options :/
        OptimizeCode = CodeOptimization.Never;


        PublicIncludePaths.AddRange(
			new string[] {
				// ... add public include paths required here ...
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
				// ... add other private include paths required here ...
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"Engine",
				"IKRig", "AnimGraphRuntime", "LiveLink",  "LiveLinkInterface",  "LiveLinkAnimationCore"
				// ... add other public dependencies that you statically link with here ...
			}
			);
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"InputCore",
				"Slate",
				"SlateCore",
				// ... add private dependencies that you statically link with here ...	
			}
			);
		
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				// ... add any modules that your module loads dynamically here ...
			}
			);
	}
}
