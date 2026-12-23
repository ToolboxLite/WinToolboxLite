; WinToolboxLite installer (Inno Setup 6).
; Build: ./build.sh --package   (output: dist\WinToolboxLite-Setup-<version>.exe)

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif

[Setup]
AppId={{75C8BBCA-287F-40A2-809F-A2C53E81FC73}
AppName=WinToolboxLite
AppVersion={#AppVersion}
AppVerName=WinToolboxLite {#AppVersion}
AppPublisher=ToolboxLite
AppPublisherURL=https://github.com/ToolboxLite/WinToolboxLite
DefaultDirName={localappdata}\Programs\WinToolboxLite
DefaultGroupName=WinToolboxLite
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=WinToolboxLite-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\WinToolboxLite.exe
UninstallDisplayName=WinToolboxLite

[Languages]
Name: "chinesesimplified"; MessagesFile: "ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加任务:"; Flags: unchecked

[Files]
Source: "..\build\WinToolboxLite.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\tools.ini"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\WinToolboxLite"; Filename: "{app}\WinToolboxLite.exe"
Name: "{group}\卸载 WinToolboxLite"; Filename: "{uninstallexe}"
Name: "{userdesktop}\WinToolboxLite"; Filename: "{app}\WinToolboxLite.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\WinToolboxLite.exe"; Description: "运行 WinToolboxLite"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "taskkill.exe"; Parameters: "/F /IM WinToolboxLite.exe"; Flags: runhidden; RunOnceId: "StopBase"

[UninstallDelete]
; Tools downloaded by the base live in tools\ next to the exe.
Type: filesandordirs; Name: "{app}\tools"
