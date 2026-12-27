#define VersionFile FileOpen(AddBackslash(SourcePath) + "..\VERSION")
#define AppVersion Trim(FileRead(VersionFile))
#expr FileClose(VersionFile)
[Setup]
#ifdef InstallerTest
AppId={{A29C838D-D1CD-4F90-A89C-590C52401A26}
#else
AppId={{C644A9CE-E123-4807-A137-114085BF064F}
#endif
AppName=留白笔记
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoTextVersion={#AppVersion}
AppVerName=留白笔记 {#AppVersion}
DefaultDirName={localappdata}\Programs\FluentNotes
DefaultGroupName=留白笔记
DisableProgramGroupPage=yes
DisableDirPage=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=FluentNotes-Setup-{#AppVersion}-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\notes-src\src\app\liubai.ico
UninstallDisplayIcon={app}\FluentNotes.exe
CloseApplications=no
RestartApplications=no
SetupLogging=yes

[Languages]
Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "快捷方式："; Flags: unchecked

[Files]
Source: "..\FluentNotes\*"; DestDir: "{app}"; Excludes: "data,data\*,FluentNotes.previous-*.exe,notes.json,notes.json.bak,app.lock,*.log"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; Only obsolete runtime files; never touch data.
Type: files; Name: "{app}\qml\FluentUI\Font\FluentIcons.ttf"
Type: files; Name: "{app}\D3Dcompiler_47.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\FluentWinUI3"
Type: files; Name: "{app}\Qt6QuickControls2FluentWinUI3.dll"
Type: files; Name: "{app}\Qt6QuickControls2FluentWinUI3StyleImpl.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\Fusion"
Type: files; Name: "{app}\Qt6QuickControls2Fusion.dll"
Type: files; Name: "{app}\Qt6QuickControls2FusionStyleImpl.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\Imagine"
Type: files; Name: "{app}\Qt6QuickControls2Imagine.dll"
Type: files; Name: "{app}\Qt6QuickControls2ImagineStyleImpl.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\Material"
Type: files; Name: "{app}\Qt6QuickControls2Material.dll"
Type: files; Name: "{app}\Qt6QuickControls2MaterialStyleImpl.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\Universal"
Type: files; Name: "{app}\Qt6QuickControls2Universal.dll"
Type: files; Name: "{app}\Qt6QuickControls2UniversalStyleImpl.dll"
Type: filesandordirs; Name: "{app}\qml\QtQuick\Controls\Windows"
Type: files; Name: "{app}\Qt6QuickControls2Windows.dll"
Type: files; Name: "{app}\Qt6QuickControls2WindowsStyleImpl.dll"
Type: filesandordirs; Name: "{app}\qmltooling"
Type: files; Name: "{app}\dxcompiler.dll"
Type: files; Name: "{app}\opengl32sw.dll"
Type: files; Name: "{app}\Qt6Quick3DUtils.dll"
Type: files; Name: "{app}\qml\FluentUI\*.a"
Type: files; Name: "{app}\qml\FluentUI\*.qrc"
Type: files; Name: "{app}\qml\Qt5Compat\GraphicalEffects\*.debug"
Type: files; Name: "{app}\qml\Qt5Compat\GraphicalEffects\*.a"
Type: files; Name: "{app}\qml\Qt5Compat\GraphicalEffects\private\*.debug"
Type: files; Name: "{app}\qml\Qt5Compat\GraphicalEffects\private\*.a"

[Icons]
Name: "{userprograms}\留白笔记"; Filename: "{app}\FluentNotes.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\留白笔记"; Filename: "{app}\FluentNotes.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\FluentNotes.exe"; Description: "打开留白笔记"; Flags: nowait postinstall skipifsilent

[Code]
function OpenNoteProcess(Access: Cardinal; Inherit: Boolean; ProcessId: Cardinal): THandle;
  external 'OpenProcess@kernel32.dll stdcall';
function GetNoteExitCode(Process: THandle; var ExitCode: Cardinal): Boolean;
  external 'GetExitCodeProcess@kernel32.dll stdcall';
function CloseNoteProcess(Process: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

function NotesRunningAt(const LockFile: String): Boolean;
var
  Lines: TArrayOfString;
  ProcessId: Integer;
  Process: THandle;
  ExitCode: Cardinal;
begin
  Result := False;
#ifdef InstallerTest
  Exit;
#endif
  if not LoadStringsFromFile(LockFile, Lines) then Exit;
  if GetArrayLength(Lines) = 0 then Exit;
  ProcessId := StrToIntDef(Lines[0], 0);
  if ProcessId <= 0 then Exit;
  Process := OpenNoteProcess($1000, False, ProcessId);
  if Process = 0 then Exit;
  try
    Result := GetNoteExitCode(Process, ExitCode) and (ExitCode = 259);
  finally
    CloseNoteProcess(Process);
  end;
end;

function NotesRunning: Boolean;
begin
  Result := NotesRunningAt(ExpandConstant('{app}\data\app.lock'));
  if not FileExists(ExpandConstant('{app}\data\notes.json')) then
    Result := Result or NotesRunningAt(ExpandConstant('{localappdata}\NoteStudio\FluentNotes\app.lock'));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if NotesRunning then Result := '留白笔记仍在运行，请从系统托盘右键菜单选择“完全退出”，然后重试安装。笔记数据将保留。';
end;

function InitializeUninstall: Boolean;
begin
  Result := not NotesRunning;
  if not Result then MsgBox('请先从系统托盘完全退出留白笔记，再进行卸载。卸载不会删除您的笔记数据。', mbInformation, MB_OK);
end;
