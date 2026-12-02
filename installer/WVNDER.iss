; ---------------------------------------------------------------------------
; WVNDER - ACNA Audio
; Installs the VST3 bundle to C:\Program Files\Common Files\VST3
; Build with scripts\package.ps1 (or: ISCC.exe installer\WVNDER.iss)
; ---------------------------------------------------------------------------

#define AppName "ACNA WVNDER"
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
WizardImageFile=..\Assets\acna-wizard.bmp
WizardSmallImageFile=..\Assets\acna-wizard-small.bmp
SetupIconFile=..\Assets\acna-audio.ico
AppId={{64AEF3B0-E32F-47AE-816E-018BF79CBC48}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\ACNA Audio\WVNDER
DefaultGroupName=ACNA Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=ACNA-WVNDER-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired={#PrivilegesLevel}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\ACNA WVNDER.exe
CloseApplications=yes
RestartApplications=no
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#AppPublisher}
VersionInfoDescription=ACNA WVNDER - simulation poly synth
ShowLanguageDialog=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; VST3 bundle - always installed to the shared VST3 folder
Source: "{#BuildDir}\VST3\ACNA WVNDER.vst3\*"; DestDir: "{#Vst3Folder}\ACNA WVNDER.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone application and documentation
Source: "{#BuildDir}\Standalone\ACNA WVNDER.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

Source: "..\docs\*.docx"; DestDir: "{app}\docs"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\ACNA WVNDER (Standalone)"; Filename: "{app}\ACNA WVNDER.exe"
Name: "{group}\Uninstall ACNA WVNDER"; Filename: "{uninstallexe}"
Name: "{autodesktop}\ACNA WVNDER"; Filename: "{app}\ACNA WVNDER.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ACNA WVNDER.exe"; Description: "{cm:LaunchProgram,ACNA WVNDER}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{#Vst3Folder}\ACNA WVNDER.vst3"

