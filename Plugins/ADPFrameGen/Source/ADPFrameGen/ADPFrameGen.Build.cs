using System.IO;
using UnrealBuildTool;

public class ADPFrameGen : ModuleRules
{
	public ADPFrameGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RHI", "RenderCore", "Renderer", "Projects" });
		// (the engine's motion vectors and depth reach us just before post-processing: FPostProcessingInputs lives in
		//  the renderer's Internal headers, which engine plugins see by themselves and project plugins don't)
		PrivateIncludePaths.Add(Path.Combine(EngineDirectory, "Source", "Runtime", "Renderer", "Internal"));
		PublicSystemLibraries.AddRange(new string[] { "d3d12.lib", "dxgi.lib", "d3dcompiler.lib" });
	}
}
