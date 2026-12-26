using UnrealBuildTool;

public class ImGuizmoLibrary : ModuleRules
{
	public ImGuizmoLibrary(ReadOnlyTargetRules Target) : base(Target)
	{
		Type = ModuleType.External;
		PublicSystemIncludePaths.Add(ModuleDirectory);
	}
}