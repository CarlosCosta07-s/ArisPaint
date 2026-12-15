#ifndef SourceDir
  #define SourceDir "..\package"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define AppName "ArisPaint"
#ifndef AppVersion
  #define AppVersion "0.2.5"
#endif

[Setup]
AppId={{B6D70CCB-7D8F-4A6C-A3DC-E6E8C9A8B357}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=CarlosCosta07-s
DefaultDirName={localappdata}\Programs\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile={#SourceDir}\LICENSE
UninstallDisplayIcon={app}\ArisPaint.exe
OutputDir={#OutputDir}
OutputBaseFilename=ArisPaint-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Tasks]
Name: "desktopicon"; Description: "Criar um atalho na área de trabalho"; GroupDescription: "Atalhos adicionais:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\ArisPaint.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\ArisPaint.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ArisPaint.exe"; Description: "Abrir {#AppName}"; Flags: nowait postinstall
