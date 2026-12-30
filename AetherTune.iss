#define MyAppName "AetherTune VST3"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Aether Audio"

[Setup]
AppId={{8E5F2A71-4C9B-42E1-A6A4-91D3D0F1B842}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commoncf64}\VST3\AetherTune.vst3
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\Output
OutputBaseFilename=AetherTune_Setup_Win64
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\build\AetherTune_artefacts\Release\VST3\AetherTune.vst3\*"; DestDir: "{commoncf64}\VST3\AetherTune.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\AetherTune.vst3"

[Messages]
FinishedLabel=Instalación completada. Abre tu DAW (FL Studio, Ableton, Reaper, Cubase) y vuelve a escanear los plugins VST3 para cargar AetherTune.
