[Setup]
AppId={{19822D81-7B99-47CB-A804-F81BC589E802}
AppName=camelliaMd
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
DefaultDirName={autopf}\camelliaMd
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
WizardStyle=modern
SetupIconFile=..\resource\camellia.ico
Uninstallable=yes
UninstallDisplayIcon={app}\camelliaMd.exe
ChangesAssociations=yes
Compression=lzma2
SolidCompression=yes
OutputDir=..\release
OutputBaseFilename=camelliaMd-{#AppVersion}-windows-x64-setup

[Languages]
Name: "zhcn"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; Flags: unchecked

[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{commonprograms}\camelliaMd"; Filename: "{app}\camelliaMd.exe"
Name: "{commondesktop}\camelliaMd"; Filename: "{app}\camelliaMd.exe"; Tasks: desktopicon

[Registry]
#define Doc "Software\Classes\camelliaMd.Markdown"
#define AppKey "Software\Classes\Applications\camelliaMd.exe"
#define Caps "Software\camelliaMd\Capabilities"
#define OpenCmd '""{app}\camelliaMd.exe"" ""%1""'
Root: HKLM; Subkey: "{#Doc}"; ValueType: string; ValueData: "Markdown 文档"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#Doc}\DefaultIcon"; ValueType: string; ValueData: """{app}\camelliaMd.exe"",-2"
Root: HKLM; Subkey: "{#Doc}\shell\open\command"; ValueType: string; ValueData: "{#OpenCmd}"
Root: HKLM; Subkey: "{#AppKey}"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "camelliaMd"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#AppKey}\shell\open\command"; ValueType: string; ValueData: "{#OpenCmd}"
Root: HKLM; Subkey: "Software\camelliaMd"; Flags: uninsdeletekeyifempty
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationName"; ValueData: "camelliaMd"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "轻量离线 Markdown 编辑器"
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\camelliaMd.exe"",0"
Root: HKLM; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "camelliaMd"; ValueData: "{#Caps}"; Flags: uninsdeletevalue
#include AssociationFile

[Run]
Filename: "{app}\camelliaMd.exe"; Description: "启动 camelliaMd"; Flags: nowait postinstall skipifsilent runasoriginaluser

