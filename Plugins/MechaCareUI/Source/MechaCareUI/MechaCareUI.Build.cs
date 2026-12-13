using UnrealBuildTool;

public class MechaCareUI : ModuleRules
{
	public MechaCareUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"Json"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Networking",
			"Sockets",
			"Projects",
			"HeadMountedDisplay",
			"AudioMixer",
			"AudioMixerCore"
		});

		// Plik z tekstami i ustawieniami trafia też do spakowanej gry.
		RuntimeDependencies.Add("$(PluginDir)/Config/MechaCare/mechacare.json", StagedFileType.NonUFS);
	}
}
