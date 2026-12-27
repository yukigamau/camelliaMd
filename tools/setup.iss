[Setup]
AppId={{19822D81-7B99-47CB-A804-F81BC589E802}
AppName=camelliaMd
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
DefaultDirName={autopf}\camelliaMd
#if Arch == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#elif Arch == "x64"
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#else
ArchitecturesAllowed=x86compatible
#endif
DisableDirPage=no
ShowLanguageDialog=yes
LanguageDetectionMethod=uilanguage
UsePreviousLanguage=no
UninstallDisplayName={code:DesktopTitle}
PrivilegesRequired=admin
DisableProgramGroupPage=yes
WizardStyle=modern
SetupIconFile=..\resource\camellia.ico
Uninstallable=yes
UninstallDisplayIcon={app}\camelliaMd.exe
ChangesAssociations=yes
Compression=lzma2
SolidCompression=yes
OutputDir=..\release\{#AppVersion}
OutputBaseFilename=camelliaMd-{#AppVersion}-windows-{#Arch}-setup

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "zhcn"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "zhtw"; MessagesFile: "compiler:Languages\ChineseTraditional.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{commonprograms}\{code:DesktopTitle}"; Filename: "{app}\camelliaMd.exe"
Name: "{commondesktop}\{code:DesktopTitle}"; Filename: "{app}\camelliaMd.exe"; Tasks: desktopicon

[Registry]
#define Doc "Software\Classes\camelliaMd.Markdown"
#define AppKey "Software\Classes\Applications\camelliaMd.exe"
#define Caps "Software\camelliaMd\Capabilities"
#define OpenCmd '""{app}\camelliaMd.exe"" ""%1""'
Root: HKLM; Subkey: "{#Doc}"; ValueType: string; ValueData: "Markdown 文档"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#Doc}\DefaultIcon"; ValueType: string; ValueData: """{app}\camelliaMd.exe"",-2"
Root: HKLM; Subkey: "{#Doc}\shell\open\command"; ValueType: string; ValueData: "{#OpenCmd}"
Root: HKLM; Subkey: "{#AppKey}"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "{code:DesktopTitle}"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#AppKey}\shell\open\command"; ValueType: string; ValueData: "{#OpenCmd}"
Root: HKLM; Subkey: "Software\camelliaMd"; Flags: uninsdeletekeyifempty
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{code:DesktopTitle}"; Flags: uninsdeletekey
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "轻量离线 Markdown 编辑器"
Root: HKLM; Subkey: "{#Caps}"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\camelliaMd.exe"",0"
Root: HKLM; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "{code:DesktopTitle}"; ValueData: "{#Caps}"; Flags: uninsdeletevalue
#include AssociationFile

[Run]
Filename: "{app}\camelliaMd.exe"; Description: "{cm:LaunchProgram,camelliaMd}"; Flags: nowait postinstall skipifsilent runasoriginaluser


[Code]
function GetUserDefaultUILanguage: Word;
  external 'GetUserDefaultUILanguage@kernel32.dll stdcall';

function DesktopTitle(Param: String): String;
begin
  if (GetUserDefaultUILanguage and $03FF) = 4 then
	Result := '山茶花Md'
  else
	Result := 'camelliaMd';
end;
