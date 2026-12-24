[Setup]
AppName=Constela
AppVersion=1.0.0
AppPublisher=DJ Rubio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallFilesDir={commonpf64}\Constela
OutputDir=.
OutputBaseFilename=Installer
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "build\Constela_artefacts\Release\VST3\Constela.vst3\*"; DestDir: "{commoncf64}\VST3\Constela.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
