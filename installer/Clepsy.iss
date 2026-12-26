; Clepsy's installer (Inno Setup 6.7). Per user, no admin rights.
; scripts\build.ps1 -Package builds it and passes:
;   AppVersion  MAJOR.MINOR.PATCH
;   StageDir    folder with the app's files (the same ones the zip has)
;   FileList    text file with the relative path of each file in StageDir
;   OutputDir   where Clepsy-<version>-x64-setup.exe goes

#if !Defined(AppVersion) || !Defined(StageDir) || !Defined(FileList) || !Defined(OutputDir)
  #error Build the installer with scripts\build.ps1 -Configuration Release -Package
#endif

[Setup]
; Identifies Clepsy to Windows and winget across versions. Never change it.
AppId={{5F0A7C1E-93D4-4B6B-8E57-C2D1A6F4B930}
AppName=Clepsy
AppVersion={#AppVersion}
AppVerName=Clepsy {#AppVersion}
AppPublisher=Mike Shamory
AppPublisherURL=https://github.com/mshamory/clepsy
AppSupportURL=https://github.com/mshamory/clepsy/issues
VersionInfoVersion={#AppVersion}
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Clepsy
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
; Closing Clepsy's window only hides it, so setup quits it with --quit instead (see [Code]).
CloseApplications=no
OutputDir={#OutputDir}
OutputBaseFilename=Clepsy-{#AppVersion}-x64-setup
SetupIconFile=..\src\app\Assets\AppIcon.ico
UninstallDisplayIcon={app}\Clepsy.exe
WizardStyle=modern dynamic
Compression=lzma2/max
SolidCompression=yes

[Messages]
; For information on the last page before installing. The same notice is in MICROSOFT-COMPONENTS.txt.
ReadyLabel2a=Click Install to continue with the installation, or click Back if you want to review or change any settings.%n%nClepsy includes Microsoft components (the Windows App SDK runtime and WebView2). By installing or using Clepsy you accept their license terms, which are in its "licenses" folder.
ReadyLabel2b=Click Install to continue with the installation.%n%nClepsy includes Microsoft components (the Windows App SDK runtime and WebView2). By installing or using Clepsy you accept their license terms, which are in its "licenses" folder.

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#FileList}"; DestDir: "{app}"; DestName: "installed-files.txt"; Flags: ignoreversion

[Icons]
; The identity and the COM class are the ones in src\app\Services\Identity.cpp. Clepsy makes the
; same Start menu shortcut itself if there is none (src\app\Services\StartMenu.cpp).
Name: "{userprograms}\Clepsy"; Filename: "{app}\Clepsy.exe"; AppUserModelID: "Clepsy.Clepsy"; AppUserModelToastActivatorCLSID: "8CAA5F85-5BB0-4A8D-BAB3-5E78C2C09B26"
Name: "{userdesktop}\Clepsy"; Filename: "{app}\Clepsy.exe"; AppUserModelID: "Clepsy.Clepsy"; AppUserModelToastActivatorCLSID: "8CAA5F85-5BB0-4A8D-BAB3-5E78C2C09B26"; Tasks: desktopicon

[Run]
Filename: "{app}\Clepsy.exe"; Description: "{cm:LaunchProgram,Clepsy}"; Flags: nowait postinstall skipifsilent

[Code]
const
  AppIdentityKey = 'Software\Classes\AppUserModelId\Clepsy.Clepsy';
  ActivatorKey = 'Software\Classes\CLSID\{8CAA5F85-5BB0-4A8D-BAB3-5E78C2C09B26}';

var
  PreviousFiles: TArrayOfString;

// Asks this copy of Clepsy to save and exit. False if it is still running afterwards.
function QuitClepsy: Boolean;
var
  Exe: String;
  ExitCode: Integer;
begin
  Exe := ExpandConstant('{app}\Clepsy.exe');
  Result := not FileExists(Exe) or
    (Exec(Exe, '--quit', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) and (ExitCode = 0));
  Log(Format('Quit Clepsy: %d', [Ord(Result)]));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if not QuitClepsy then
    Result := 'Clepsy is still running. Quit it from its icon in the notification area, then try again.';
end;

function InList(const Files: TArrayOfString; const Name: String): Boolean;
var
  I: Integer;
begin
  Result := True;
  for I := 0 to GetArrayLength(Files) - 1 do
    if CompareText(Files[I], Name) = 0 then
      Exit;
  Result := False;
end;

// Deletes the files the previous version installed and this one doesn't have. Only files
// setup itself put there: anything else in the folder stays.
procedure DeleteDroppedFiles;
var
  Files: TArrayOfString;
  I: Integer;
  Name, Dir: String;
begin
  if not LoadStringsFromFile(ExpandConstant('{app}\installed-files.txt'), Files) or (GetArrayLength(Files) = 0) then
    Exit;
  for I := 0 to GetArrayLength(PreviousFiles) - 1 do
  begin
    Name := PreviousFiles[I];
    if (Name = '') or (Pos('..', Name) > 0) or (Pos(':', Name) > 0) or (Name[1] = '\') or InList(Files, Name) then
      Continue;
    Log('Deleting file dropped by this version: ' + Name);
    DeleteFile(ExpandConstant('{app}\') + Name);
    Dir := ExtractFileDir(Name);
    while (Dir <> '') and RemoveDir(ExpandConstant('{app}\') + Dir) do // only if empty
      Dir := ExtractFileDir(Dir);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
    LoadStringsFromFile(ExpandConstant('{app}\installed-files.txt'), PreviousFiles)
  else if CurStep = ssPostInstall then
    DeleteDroppedFiles;
end;

// Clepsy registers its notifications for whichever copy ran last. Leave them alone if that
// is a portable copy.
function OwnsNotifications: Boolean;
var
  Server: String;
begin
  Result := RegQueryStringValue(HKCU, ActivatorKey + '\LocalServer32', '', Server) and
    (CompareText(RemoveQuotes(Server), ExpandConstant('{app}\Clepsy.exe')) = 0);
end;

// When Clepsy quits it leaves its alarms with Windows as scheduled notifications, which
// would still ring after the uninstall.
procedure ClearNotifications;
var
  ExitCode: Integer;
begin
  if OwnsNotifications and FileExists(ExpandConstant('{app}\Clepsy.exe')) then
    Exec(ExpandConstant('{app}\Clepsy.exe'), '--clear-notifications', '', SW_HIDE, ewWaitUntilTerminated, ExitCode);
end;

procedure DeleteNotificationIdentity;
begin
  if OwnsNotifications then
  begin
    RegDeleteKeyIncludingSubkeys(HKCU, ActivatorKey);
    RegDeleteKeyIncludingSubkeys(HKCU, AppIdentityKey);
  end;
end;

procedure DeleteData;
var
  Dir: String;
  Attempt: Integer;
begin
  Dir := ExpandConstant('{localappdata}\Clepsy');
  for Attempt := 1 to 10 do // another program may have a file open for a moment
  begin
    if DelTree(Dir, True, True, True) or not DirExists(Dir) then
      Exit;
    Sleep(300);
  end;
  SuppressibleMsgBox('Your timers, alarms and settings could not be deleted. They are in this folder:' + #13#10#13#10 + Dir,
    mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    if not QuitClepsy then
    begin
      SuppressibleMsgBox('Clepsy is still running. Quit it from its icon in the notification area, then try again.',
        mbError, MB_OK, IDOK);
      Abort;
    end;
    ClearNotifications;
  end
  else if CurUninstallStep = usPostUninstall then
  begin
    DeleteNotificationIdentity;
    if not UninstallSilent and DirExists(ExpandConstant('{localappdata}\Clepsy')) and
       (SuppressibleMsgBox('Also delete your timers, alarms and settings?' + #13#10#13#10 +
         'Choose No to keep them for a later install or a portable copy of Clepsy.',
         mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES) then
      DeleteData;
  end;
end;
