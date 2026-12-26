; FAS1 Windows installer — Inno Setup 6
#define AppName "FAS1"
#define AppVersion "0.1.0-preview"
#define AppPublisher "FAS1 Project"

[Setup]
AppId={{D6C2F8A1-2E3B-4A17-9D52-7A8B2F3C10F1}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\FAS1
DefaultGroupName=FAS1
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=FAS1-Setup-{#AppVersion}-x64
ArchitecturesInstallIn64BitMode=x64
ArchitecturesAllowed=x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
UninstallDisplayIcon={app}\FAS1.exe
SetupLogging=yes

[Languages]
Name: "brazilian Portuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na Área de Trabalho"; GroupDescription: "Atalhos adicionais:"; Flags: unchecked

[Files]
Source: "..\dist\FAS1-portable\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\FAS1"; Filename: "{app}\FAS1.exe"
Name: "{autodesktop}\FAS1"; Filename: "{app}\FAS1.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\FAS1.exe"; Description: "Abrir FAS1"; Flags: postinstall nowait skipifsilent
