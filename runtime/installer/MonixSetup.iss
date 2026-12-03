; Script generated for the Monix Windows x64 beta installer.
#define AppName "Monix"
#define AppVersion "1.0.0-beta.2"
#define AppPublisher "Weird Stuff"
#define AppExeName "Monix.exe"
#define PublishDir "..\release\Monix-1.0.0-beta.2-win-x64"

[Setup]
AppId={{8C4B6D7A-2E9F-4F8D-A761-3D4B8F8D31C2}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL=https://github.com/belfegor442/Monix-31ago-stable
DefaultDirName={localappdata}\Programs\Monix
DefaultGroupName=Monix
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0.17763
OutputDir=..\release
OutputBaseFilename=Monix-Setup-{#AppVersion}-win-x64
SetupIconFile=..\..\src\windows\desktop\Monix.Desktop\Assets\Monix.ico
UninstallDisplayIcon={app}\Monix.exe
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
RestartApplications=no
ChangesAssociations=no
Uninstallable=yes
VersionInfoVersion=1.0.0.2
VersionInfoCompany={#AppPublisher}
VersionInfoDescription=Monix Windows x64 Installer
VersionInfoProductName=Monix
VersionInfoProductVersion=1.0.0.2

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: checkedonce

[Files]
Source: "{#PublishDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Monix"; Filename: "{app}\Monix.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Monix"; Filename: "{app}\Monix.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Monix.exe"; Description: "Launch Monix"; Flags: postinstall nowait skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\_update_staging"
Type: filesandordirs; Name: "{app}\hardware"
