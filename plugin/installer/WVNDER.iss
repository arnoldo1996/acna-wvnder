; ---------------------------------------------------------------------------
; WVNDER - ACNA Audio
; Installs the VST3 bundle to C:\Program Files\Common Files\VST3
; Build with scripts\package.ps1 (or: ISCC.exe installer\WVNDER.iss)
; ---------------------------------------------------------------------------

#define AppName "WVNDER"
#define AppVersion "1.0.0"
#define AppPublisher "ACNA Audio"

#ifndef Vst3Folder
  #define Vst3Folder "{commonpf64}\Common Files\VST3"
#endif

#ifndef PrivilegesLevel
  #define PrivilegesLevel "admin"
#endif

#define BuildDir "..\build\WVNDER_artefacts\Release"

[Setup]
AppId={{64AEF3B0-E32F-47AE-816E-018BF79CBC48}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\ACNA Audio\{#AppName}
DefaultGroupName=ACNA Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=WVNDER-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired={#PrivilegesLevel}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\WVNDER.exe
CloseApplications=yes
RestartApplications=no
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#AppPublisher}
VersionInfoDescription=WVNDER - simulation poly synth
ShowLanguageDialog=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; VST3 bundle - always installed to the shared VST3 folder
Source: "{#BuildDir}\VST3\WVNDER.vst3\*"; DestDir: "{#Vst3Folder}\WVNDER.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone application and documentation
Source: "{#BuildDir}\Standalone\WVNDER.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\WVNDER (Standalone)"; Filename: "{app}\WVNDER.exe"
Name: "{group}\Uninstall WVNDER"; Filename: "{uninstallexe}"
Name: "{autodesktop}\WVNDER"; Filename: "{app}\WVNDER.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\WVNDER.exe"; Description: "{cm:LaunchProgram,WVNDER}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{#Vst3Folder}\WVNDER.vst3"
