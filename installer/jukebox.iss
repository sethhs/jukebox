#define AppVersion "1.0.0"
#define Root ".."

[Setup]
AppId={{F120A7D9-8278-414A-B5DC-9DDE66D7EC63}
AppName=Jukebox
AppVersion={#AppVersion}
AppPublisher=Jukebox
VersionInfoVersion={#AppVersion}
DefaultDirName={commoncf64}\VST3\Jukebox.vst3
DisableDirPage=yes
DisableWelcomePage=no
DisableProgramGroupPage=yes
Compression=lzma2/max
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=Output
OutputBaseFilename=jukebox-installer-v{#AppVersion}-win-x64
SolidCompression=yes
WizardStyle=modern dark includetitlebar hidebevels
WizardBackColor=#1d233d
WizardImageBackColor=#1d233d
WizardImageFile=art\side.bmp
WizardSmallImageFile=art\small.bmp
SetupIconFile=art\jukebox.ico
UninstallFilesDir={commonpf64}\Jukebox
UninstallDisplayIcon={commonpf64}\Jukebox\jukebox.ico
UninstallDisplayName=Jukebox (VST3 plugin)
UsedUserAreasWarning=no
CloseApplications=no

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Jukebox FX.vst3"
Type: filesandordirs; Name: "{app}\Contents"
Type: files; Name: "{app}\unins*.*"

[Files]
Source: "{#Root}\build\Jukebox_artefacts\Release\VST3\Jukebox.vst3\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
Source: "{#Root}\build\Jukebox_artefacts\Release\Standalone\Jukebox.exe"; DestDir: "{commonpf64}\Jukebox"; Flags: ignoreversion
Source: "{#Root}\LICENSE"; DestDir: "{commonpf64}\Jukebox"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "art\jukebox.ico"; DestDir: "{commonpf64}\Jukebox"; Flags: ignoreversion
Source: "THIRD-PARTY.txt"; DestDir: "{commonpf64}\Jukebox"; Flags: ignoreversion

[Dirs]
Name: "{userdocs}\Jukebox"; Flags: uninsneveruninstall

[Icons]
Name: "{autoprograms}\Jukebox\Jukebox"; Filename: "{commonpf64}\Jukebox\Jukebox.exe"
Name: "{autoprograms}\Jukebox\Jukebox songs"; Filename: "{userdocs}\Jukebox"
Name: "{autoprograms}\Jukebox\Uninstall Jukebox"; Filename: "{uninstallexe}"; IconFilename: "{commonpf64}\Jukebox\jukebox.ico"

[UninstallDelete]
Type: filesandordirs; Name: "{app}"

[Messages]
WelcomeLabel1=Jukebox
WelcomeLabel2=Click GENERATE SONG and Jukebox writes a whole song, then lets you drag it straight into FL Studio. Drop one of its 18 discs in for its sound.%n%nClose FL Studio before you continue.
FinishedLabel=Jukebox is installed.%n%nIn FL Studio: Options > Manage plugins > Find installed plugins, then add Jukebox as a channel instrument. The Start menu also has Jukebox on its own, and the folder your songs are saved in.

[Code]
function FLRunning(): Boolean;
var Locator, Wmi, Procs: Variant;
begin
  Locator := CreateOleObject('WbemScripting.SWbemLocator');
  Wmi := Locator.ConnectServer('', 'root\CIMV2', '', '');
  Procs := Wmi.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE Name = "FL64.exe" OR Name = "FL.exe" OR Name = "ilbridge.exe" OR Name = "Jukebox.exe"');
  Result := Procs.Count > 0;
end;

function WaitForFLClosed(): Boolean;
begin
  Result := True;
  while Result and FLRunning() do
    Result := MsgBox('FL Studio (or Jukebox) is open. Save your project, close it, then click OK.', mbInformation, MB_OKCANCEL) = IDOK;
end;

const UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{F120A7D9-8278-414A-B5DC-9DDE66D7EC63}_is1';

var Uninstaller: String;

function InstalledUninstaller(): String;
begin
  Result := '';
  if RegQueryStringValue(HKLM64, UninstallKey, 'UninstallString', Result) then
    Result := RemoveQuotes(Result);
  if not FileExists(Result) then Result := '';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var Code, I: Integer;
begin
  Result := '';
  if Uninstaller = '' then Exit;
  Exec(Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code);
  for I := 1 to 100 do
  begin
    if not FileExists(Uninstaller) then Exit;
    Sleep(100);
  end;
end;

var ModePage: TInputOptionWizardPage; Leaving: Boolean;

function InitializeSetup(): Boolean;
begin
  Result := WaitForFLClosed();
  Uninstaller := InstalledUninstaller();
end;

procedure InitializeWizard();
begin
  if Uninstaller = '' then Exit;
  ModePage := CreateInputOptionPage(wpWelcome, 'Jukebox is already installed', 'What do you want to do with the copy on this PC?',
    'Your songs are kept either way.', True, False);
  ModePage.Add('Repair: Delete the current copy and install a fresh one');
  ModePage.Add('Uninstall: Remove Jukebox from this PC');
  ModePage.Values[0] := True;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = wpWelcome) and (Uninstaller <> '');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var Code: Integer;
begin
  Result := True;
  if (ModePage <> nil) and (CurPageID = ModePage.ID) and ModePage.Values[1] then
  begin
    ShellExec('', Uninstaller, '', '', SW_SHOW, ewNoWait, Code);
    Leaving := True;
    WizardForm.Close;
    Result := False;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if Leaving then Confirm := False;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (ModePage <> nil) and (CurPageID = ModePage.ID) then
    WizardForm.NextButton.Caption := 'Continue';
end;

function InitializeUninstall(): Boolean;
begin
  if UninstallSilent() then
    Result := not FLRunning()
  else
    Result := WaitForFLClosed();
end;
