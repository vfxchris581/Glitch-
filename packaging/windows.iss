; Inno Setup script: iscc /DAppVersion=1.0.0 packaging\windows.iss
#ifndef AppVersion
  #error Pass the version with /DAppVersion=x.y.z
#endif

[Setup]
AppId={{6E0C3E4B-6A53-4C57-9B0B-7C1E7F0C5D21}
AppName=PLL Glitch
AppVersion={#AppVersion}
AppPublisher=vfxchris581
AppPublisherURL=https://github.com/vfxchris581/Glitch-
DefaultDirName={autopf}\PLL Glitch
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=PLL-Glitch-{#AppVersion}-Windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=PLL Glitch (VST3)

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\PLL Glitch.vst3"

[Files]
Source: "..\build\PLLGlitch_artefacts\Release\VST3\PLL Glitch.vst3\*"; DestDir: "{commoncf64}\VST3\PLL Glitch.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\docs\USER_MANUAL.md"; DestDir: "{app}"
Source: "..\LICENSE"; DestDir: "{app}"

[UninstallDelete]
Type: dirifempty; Name: "{commoncf64}\VST3\PLL Glitch.vst3"
