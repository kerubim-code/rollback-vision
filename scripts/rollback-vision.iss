#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

#define MyAppName "Rollback Vision"
#define MyAppPublisher "kerubim-code"
#define MyAppURL "https://github.com/kerubim-code/rollback-vision"

[Setup]
AppId={{02D7EBCF-C8EC-48DC-B31C-CAF7AC4D236A}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases
AppCopyright=Copyright (C) 2026 kerubim-code
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductVersion={#MyAppVersion}.0
VersionInfoProductName={#MyAppName}
VersionInfoDescription=Installateur de Rollback Vision pour OBS Studio
VersionInfoCompany={#MyAppPublisher}
DefaultDirName={commonappdata}\obs-studio\plugins\rollback-vision
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
UsePreviousAppDir=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.18362
OutputDir=..\dist
OutputBaseFilename=RollbackVision-Setup
SetupIconFile=..\assets\rollback-vision.ico
UninstallDisplayIcon={app}\bin\64bit\rollback-vision.dll
UninstallDisplayName={#MyAppName}
WizardStyle=modern dynamic
WizardImageFile=..\assets\wizard-large.png
WizardSmallImageFile=..\assets\wizard-small.png
Compression=lzma2/max
SolidCompression=yes
ShowLanguageDialog=no
CloseApplications=no
RestartApplications=no
AllowNoIcons=yes

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[InstallDelete]
Type: filesandordirs; Name: "{commonappdata}\obs-studio\plugins\obs-delayed-capture"

[Files]
Source: "{tmp}\rollback-vision.dll"; DestDir: "{app}\bin\64bit"; Flags: external ignoreversion
Source: "{tmp}\en-US.ini"; DestDir: "{app}\data\locale"; Flags: external ignoreversion
Source: "{tmp}\fr-FR.ini"; DestDir: "{app}\data\locale"; Flags: external ignoreversion

[Run]
Filename: "{code:GetObsExe}"; Description: "Lancer OBS Studio"; Flags: nowait postinstall skipifsilent runasoriginaluser

[Code]
const
  UninstallKey = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{02D7EBCF-C8EC-48DC-B31C-CAF7AC4D236A}_is1';
  DownloadBase = 'https://github.com/kerubim-code/rollback-vision/releases/latest/download/';
  FileDll = 'rollback-vision.dll';
  FileEnUs = 'en-US.ini';
  FileFrFr = 'fr-FR.ini';
  FileVersion = 'rollback-vision-version.txt';

var
  ActionPage: TInputOptionWizardPage;
  DownloadPage: TDownloadWizardPage;
  ObsExe: String;
  UninstallerPath: String;
  InstalledVersion: String;
  PluginVersion: String;
  Installed: Boolean;
  DownloadDone: Boolean;
  DownloadError: String;

function CRLF(): String;
begin
  Result := Chr(13) + Chr(10);
end;

procedure ExitZero;
var
  Dll: HMODULE;
  Err: Integer;
  R: NativeInt;
begin
  Dll := LoadDLL('kernel32.dll', Err);
  if Dll <> 0 then
    CallDLLProc(Dll, 'ExitProcess', 0, 0, R);
end;

function TrimQuotes(const Value: String): String;
begin
  Result := Trim(Value);
  if (Length(Result) >= 2) and (Result[1] = '"') and (Result[Length(Result)] = '"') then
    Result := Copy(Result, 2, Length(Result) - 2);
end;

function CleanExePath(const Value: String): String;
var
  P: Integer;
begin
  Result := Trim(Value);
  if (Length(Result) > 0) and (Result[1] = '"') then
  begin
    P := Pos('"', Copy(Result, 2, Length(Result)));
    if P > 0 then
      Result := Copy(Result, 2, P - 1)
    else
      Result := Copy(Result, 2, Length(Result));
  end
  else
  begin
    P := Pos(',0', Result);
    if P > 0 then
      Result := Copy(Result, 1, P - 1);
    P := Pos(', -', Result);
    if P > 0 then
      Result := Copy(Result, 1, P - 1);
  end;
  Result := Trim(Result);
end;

function TryObsPath(const Path: String): Boolean;
var
  P: String;
begin
  P := CleanExePath(Path);
  Result := (P <> '') and FileExists(P) and (Pos('obs64.exe', LowerCase(P)) > 0);
  if Result then
    ObsExe := P;
end;

function FindObsExe(): String;
var
  V: String;
  Base: String;
begin
  ObsExe := '';
  Result := '';

  if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'DisplayIcon', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;
  if RegQueryStringValue(HKLM, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'DisplayIcon', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;
  if RegQueryStringValue(HKCU32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'DisplayIcon', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;
  if RegQueryStringValue(HKCU, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'DisplayIcon', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;

  if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'InstallLocation', Base) then
    if TryObsPath(AddBackslash(Base) + 'bin\64bit\obs64.exe') then begin Result := ObsExe; Exit; end;
  if RegQueryStringValue(HKLM, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio', 'InstallLocation', Base) then
    if TryObsPath(AddBackslash(Base) + 'bin\64bit\obs64.exe') then begin Result := ObsExe; Exit; end;

  if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\obs64.exe', '', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;
  if RegQueryStringValue(HKLM, 'SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\obs64.exe', '', V) then
    if TryObsPath(V) then begin Result := ObsExe; Exit; end;

  if TryObsPath(ExpandConstant('{commonpf}\obs-studio\bin\64bit\obs64.exe')) then begin Result := ObsExe; Exit; end;
  if TryObsPath(ExpandConstant('{commonpf32}\obs-studio\bin\64bit\obs64.exe')) then begin Result := ObsExe; Exit; end;
  if TryObsPath(ExpandConstant('{commonpf}\OBS Studio\bin\64bit\obs64.exe')) then begin Result := ObsExe; Exit; end;
  if TryObsPath(ExpandConstant('{commonpf32}\OBS Studio\bin\64bit\obs64.exe')) then begin Result := ObsExe; Exit; end;
end;

function GetObsExe(Param: String): String;
begin
  Result := ObsExe;
end;

function GetInstalledUninstaller(out Version: String): String;
var
  S: String;
begin
  Result := '';
  Version := '';

  if RegQueryStringValue(HKLM, UninstallKey, 'UninstallString', S) then
  begin
    S := TrimQuotes(S);
    if FileExists(S) then
    begin
      Result := S;
      if not RegQueryStringValue(HKLM, UninstallKey, 'DisplayVersion', Version) then
        Version := '';
      Exit;
    end;
  end;

  if RegQueryStringValue(HKLM32, UninstallKey, 'UninstallString', S) then
  begin
    S := TrimQuotes(S);
    if FileExists(S) then
    begin
      Result := S;
      if not RegQueryStringValue(HKLM32, UninstallKey, 'DisplayVersion', Version) then
        Version := '';
      Exit;
    end;
  end;
end;

function HasArg(const Value: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), Value) = 0 then
    begin
      Result := True;
      Exit;
    end;
end;

function HasUninstallSwitch(): Boolean;
begin
  Result := HasArg('/UNINSTALL') or HasArg('-UNINSTALL') or HasArg('--UNINSTALL');
end;

function IsAnySilent(): Boolean;
begin
  Result := HasArg('/SILENT') or HasArg('/VERYSILENT') or HasArg('-SILENT') or HasArg('-VERYSILENT') or
            HasArg('--SILENT') or HasArg('--VERYSILENT');
end;

function CliUninstallParams(): String;
begin
  if HasArg('/VERYSILENT') or HasArg('-VERYSILENT') or HasArg('--VERYSILENT') then
    Result := '/VERYSILENT'
  else if HasArg('/SILENT') or HasArg('-SILENT') or HasArg('--SILENT') then
    Result := '/SILENT'
  else
    Result := '';
  if (Result <> '') and (HasArg('/SUPPRESSMSGBOXES') or HasArg('-SUPPRESSMSGBOXES') or HasArg('--SUPPRESSMSGBOXES')) then
    Result := Result + ' /SUPPRESSMSGBOXES';
  if Result <> '' then
    Result := Result + ' /NORESTART';
end;

function InitializeSetup(): Boolean;
var
  Params: String;
  ResultCode: Integer;
begin
  Result := True;
  ObsExe := FindObsExe();
  UninstallerPath := GetInstalledUninstaller(InstalledVersion);
  Installed := UninstallerPath <> '';

  if HasUninstallSwitch() then
  begin
    Result := False;
    if not Installed then
    begin
      if not IsAnySilent() then
        MsgBox('Rollback Vision n''est pas installé sur cet ordinateur.', mbInformation, MB_OK);
      Exit;
    end;
    if CheckForMutexes('OBSStudioCore') then
    begin
      if not IsAnySilent() then
        MsgBox('OBS Studio est actuellement ouvert.' + CRLF + CRLF +
               'Fermez OBS Studio puis relancez la désinstallation.', mbError, MB_OK);
      Exit;
    end;
    Params := CliUninstallParams();
    if not Exec(UninstallerPath, Params, '', SW_SHOWNORMAL, ewWaitUntilTerminated, ResultCode) then
    begin
      if not IsAnySilent() then
        MsgBox('Impossible de lancer le désinstalleur de Rollback Vision.', mbError, MB_OK);
      Exit;
    end;
    ExitZero;
    Exit;
  end;

  if (not Installed) and (ObsExe = '') then
  begin
    SuppressibleMsgBox('OBS Studio n''a pas été trouvé sur cet ordinateur.' + CRLF + CRLF +
                       'Installez OBS Studio, puis relancez cet installateur.', mbCriticalError, MB_OK, IDOK);
    Result := False;
  end;
end;

procedure InitializeWizard();
begin
  DownloadPage := CreateDownloadPage('Téléchargement de Rollback Vision',
    'Téléchargement de la dernière version du plugin depuis GitHub...', nil);
  DownloadPage.ShowBaseNameInsteadOfUrl := True;

  if Installed then
  begin
    ActionPage := CreateInputOptionPage(wpWelcome, 'Gérer Rollback Vision',
      'Rollback Vision est déjà installé sur cet ordinateur.',
      'Choisissez l''opération à effectuer, puis cliquez sur Suivant.', True, False);
    ActionPage.Add('Mettre à jour ou réinstaller le plugin (télécharge la dernière version depuis GitHub)');
    ActionPage.Add('Désinstaller le plugin');
    if InstalledVersion <> '' then
      ActionPage.Description := 'Rollback Vision ' + InstalledVersion +
        ' est déjà installé sur cet ordinateur.' + CRLF + CRLF +
        'Choisissez l''opération à effectuer, puis cliquez sur Suivant.';
    ActionPage.Values[0] := True;
  end;
end;

function ValidateDownloads(): Boolean;
var
  Tmp: String;
  S: AnsiString;
  Size: Int64;
begin
  Result := False;
  DownloadError := '';
  Tmp := AddBackslash(ExpandConstant('{tmp}'));

  if (not FileSize64(Tmp + FileDll, Size)) or (Size < 100000) or (not LoadStringFromFile(Tmp + FileDll, S)) or
     (Copy(S, 1, 2) <> 'MZ') then
  begin
    DownloadError := 'Le fichier rollback-vision.dll téléchargé depuis GitHub est invalide.';
    Exit;
  end;

  if (not LoadStringFromFile(Tmp + FileEnUs, S)) or (Pos('Source.Name=', S) <> 1) then
  begin
    DownloadError := 'Le fichier de traduction en-US.ini téléchargé depuis GitHub est invalide.';
    Exit;
  end;

  if (not LoadStringFromFile(Tmp + FileFrFr, S)) or (Pos('Source.Name=', S) <> 1) then
  begin
    DownloadError := 'Le fichier de traduction fr-FR.ini téléchargé depuis GitHub est invalide.';
    Exit;
  end;

  if not LoadStringFromFile(Tmp + FileVersion, S) then
  begin
    DownloadError := 'Le fichier de version du plugin est introuvable dans la dernière release GitHub.';
    Exit;
  end;
  PluginVersion := Trim(S);
  Result := True;
end;

function EnsureObsClosed(): Boolean;
begin
  Result := True;
  while CheckForMutexes('OBSStudioCore') do
  begin
    if WizardSilent then
    begin
      Log('OBS Studio est en cours d''exécution.');
      Result := False;
      Exit;
    end;
    if MsgBox('OBS Studio est actuellement ouvert.' + CRLF + CRLF +
              'Fermez OBS Studio, puis cliquez sur OK pour continuer.', mbConfirmation, MB_OKCANCEL) <> IDOK then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

function DownloadLatestPlugin(): Boolean;
var
  Error: String;
begin
  Result := False;
  if not EnsureObsClosed() then
    Exit;

  DownloadPage.Clear;
  DownloadPage.Add(DownloadBase + FileDll, '', FileDll);
  DownloadPage.Add(DownloadBase + FileEnUs, '', FileEnUs);
  DownloadPage.Add(DownloadBase + FileFrFr, '', FileFrFr);
  DownloadPage.Add(DownloadBase + FileVersion, '', FileVersion);

  if not WizardSilent then
    DownloadPage.Show;
  try
    try
      DownloadPage.Download;
      DownloadDone := True;
      Result := ValidateDownloads();
      if not Result then
        SuppressibleMsgBox(DownloadError, mbCriticalError, MB_OK, IDOK);
    except
      DownloadDone := False;
      if DownloadPage.AbortedByUser then
        Log('Téléchargement annulé par l''utilisateur.')
      else
      begin
        Error := Format('%s : %s', [DownloadPage.LastBaseNameOrUrl, GetExceptionMessage]);
        Log('Échec du téléchargement : ' + Error);
        SuppressibleMsgBox('Impossible de télécharger la dernière version de Rollback Vision depuis GitHub.' +
                           CRLF + CRLF + 'Vérifiez votre connexion Internet, puis réessayez.' +
                           CRLF + Error, mbCriticalError, MB_OK, IDOK);
      end;
      Result := False;
    end;
  finally
    if not WizardSilent then
      DownloadPage.Hide;
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  ResultCode: Integer;
begin
  Result := True;

  if (ActionPage <> nil) and (CurPageID = ActionPage.ID) and ActionPage.Values[1] then
  begin
    if CheckForMutexes('OBSStudioCore') then
    begin
      MsgBox('OBS Studio est actuellement ouvert.' + CRLF + CRLF +
             'Fermez OBS Studio puis relancez la désinstallation.', mbError, MB_OK);
      Result := False;
      Exit;
    end;
    if not Exec(UninstallerPath, '', '', SW_SHOWNORMAL, ewWaitUntilTerminated, ResultCode) then
    begin
      MsgBox('Impossible de lancer le désinstalleur de Rollback Vision.', mbError, MB_OK);
      Result := False;
      Exit;
    end;
    ExitZero;
    Result := False;
    Exit;
  end;

  if CurPageID = wpReady then
    Result := DownloadLatestPlugin();
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
var
  ActionText: String;
begin
  if Installed then
    ActionText := 'Mettre à jour ou réinstaller Rollback Vision avec la dernière version publiée sur GitHub.'
  else
    ActionText := 'Installer Rollback Vision avec la dernière version publiée sur GitHub.';

  Result := ActionText + NewLine + NewLine +
            Space + 'Dossier d''installation : ' + ExpandConstant('{app}') + NewLine +
            Space + 'OBS Studio : ' + ObsExe + NewLine +
            Space + 'Source du téléchargement : https://github.com/kerubim-code/rollback-vision/releases/latest';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  NeedsRestart := False;

  if (ObsExe = '') or (not FileExists(ObsExe)) then
  begin
    Result := 'OBS Studio n''a pas été trouvé sur cet ordinateur. Installez OBS Studio puis relancez l''installation.';
    Exit;
  end;

  while CheckForMutexes('OBSStudioCore') do
  begin
    if WizardSilent then
    begin
      Result := 'OBS Studio est en cours d''exécution. Fermez OBS Studio puis relancez l''installation.';
      Exit;
    end;
    if MsgBox('OBS Studio est actuellement ouvert.' + CRLF + CRLF +
              'Fermez OBS Studio, puis cliquez sur OK pour continuer l''installation.', mbConfirmation, MB_OKCANCEL) <> IDOK then
    begin
      Result := 'Installation interrompue : OBS Studio est en cours d''exécution.';
      Exit;
    end;
  end;

  if not DownloadDone then
    Result := 'Les fichiers du plugin n''ont pas été téléchargés. Revenez à l''écran précédent pour réessayer.';
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpFinished then
  begin
    if PluginVersion <> '' then
      WizardForm.FinishedLabel.Caption :=
        'Rollback Vision ' + PluginVersion + ' a été installé.' + CRLF + CRLF +
        'Démarrez OBS Studio pour charger le plugin. Pour le mettre à jour ou le désinstaller, relancez cet installateur.'
    else
      WizardForm.FinishedLabel.Caption :=
        'Rollback Vision a été installé.' + CRLF + CRLF +
        'Démarrez OBS Studio pour charger le plugin. Pour le mettre à jour ou le désinstaller, relancez cet installateur.';
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := True;
  if CheckForMutexes('OBSStudioCore') then
  begin
    if not UninstallSilent then
      MsgBox('OBS Studio est actuellement ouvert.' + CRLF + CRLF +
             'Fermez OBS Studio puis relancez la désinstallation.', mbError, MB_OK);
    Result := False;
  end;
end;
