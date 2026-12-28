[Setup]
AppId={{7D3E6A1A-8B4C-4F55-9A1D-3B5C1E2F4A90}
AppName=Cat Cursor
AppVersion=1.4.0
AppPublisher=Cat Cursor
DefaultDirName={autopf}\Cat Cursor
DefaultGroupName=Cat Cursor
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=cat.ico
UninstallDisplayIcon={app}\Cat Cursor.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
OutputDir=dist
OutputBaseFilename=Cat-Cursor-Setup-Windows-amd64

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "out\Cat Cursor.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Cat Cursor"; Filename: "{app}\Cat Cursor.exe"
Name: "{group}\{cm:UninstallProgram,Cat Cursor}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Cat Cursor"; Filename: "{app}\Cat Cursor.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Cat Cursor.exe"; Description: "{cm:LaunchProgram,Cat Cursor}"; Flags: nowait postinstall skipifsilent
