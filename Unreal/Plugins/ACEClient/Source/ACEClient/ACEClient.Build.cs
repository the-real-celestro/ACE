using UnrealBuildTool;
using System.IO;

public class ACEClient : ModuleRules
{
	public ACEClient(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
            "Core",
            "ApplicationCore",
			"CoreUObject",
			"Engine",
			"Sockets",
			"Networking",
			"InputCore",
			"HeadMountedDisplay",
			"XRBase",
			"UMG",
			"Slate",
			"SlateCore",
			"ProceduralMeshComponent",
			"MeshDescription",
			"StaticMeshDescription",
			"Json",
			"JsonUtilities",
			"Projects",
			"ImageWrapper",
			"Landscape"
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI", "HTTP", "XmlParser", "AssetRegistry", "ACERetailRender", "PhysicsCore", "Chaos" });
		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL", "ICU", "Expat");
		if (Target.Platform == UnrealTargetPlatform.Linux)
		{
			AddEngineThirdPartyPrivateStaticDependencies(Target, "SDL3");
		}
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("Crypt32.lib");
			PublicSystemLibraries.Add("Ole32.lib");
			PublicSystemLibraries.Add("Shell32.lib");
		}
		if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			// Launcher passwords are stored in the macOS Keychain.
			PublicFrameworks.Add("Security");
			PublicFrameworks.Add("AppKit");
		}
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.Add("Launch");
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "ACEClient_Android.xml"));
		}
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
		RuntimeDependencies.Add("$(PluginDir)/Docs/UI/Resolved/*.json", StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(EngineDir)/Content/Slate/Fonts/DroidSansMono.ttf", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Resources/Fonts/...", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Resources/Icons/...", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/ClientMods/...", StagedFileType.UFS);
        RuntimeDependencies.Add("$(PluginDir)/Docs/Plugins/...", StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(PluginDir)/Data/Personal/...", StagedFileType.NonUFS); // personal: far-windows
	}
}
