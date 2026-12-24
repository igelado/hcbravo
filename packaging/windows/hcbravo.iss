; SPDX-License-Identifier: LGPL-2.1-only
; Inno Setup script for HCBravo (Profile Editor, CLI tools, and X-Plane 12 plugin payload).
; Build with: iscc /DVersion=0.0.1 /DStageDir=build\stage /DOutputDir=build\dist packaging\windows\hcbravo.iss

#ifndef Version
  #define Version "0.0.1-dev"
#endif
#ifndef StageDir
  #define StageDir "..\..\build\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\build\dist"
#endif

[Setup]
AppId={{8D6E7B9C-3E4F-4E2A-9B1F-5C7D8E9F0A1B}
AppName=HCBravo
AppVersion={#Version}
AppPublisher=HCBravo Contributors
DefaultDirName={autopf}\HCBravo
DefaultGroupName=HCBravo
AllowNoIcons=yes
LicenseFile={#StageDir}\LICENSE.md
SetupIconFile={#SourcePath}\hcbravo.ico
UninstallDisplayIcon={app}\hcbravo-profile-editor.exe
OutputDir={#OutputDir}
OutputBaseFilename=HCBravo-Setup-{#Version}-win64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ChangesEnvironment=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "addtopath"; Description: "Add HCBravo CLI tools (hcbravo-install, hcbravo-validate) to PATH"; GroupDescription: "Command-line tools:"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\HCBravo Profile Editor"; Filename: "{app}\hcbravo-profile-editor.exe"
Name: "{group}\{cm:UninstallProgram,HCBravo}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\HCBravo Profile Editor"; Filename: "{app}\hcbravo-profile-editor.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Environment"; ValueType: expandsz; ValueName: "Path"; ValueData: "{code:FormatNewPath}"; Tasks: addtopath; Check: (not IsAdminInstallMode) and NeedsAddPath(ExpandConstant('{app}'))
Root: HKLM; Subkey: "SYSTEM\CurrentControlSet\Control\Session Manager\Environment"; ValueType: expandsz; ValueName: "Path"; ValueData: "{code:FormatNewPath}"; Tasks: addtopath; Check: IsAdminInstallMode and NeedsAddPath(ExpandConstant('{app}'))

[Code]
var
  XPlanePage: TWizardPage;
  XPlaneDirEdit: TNewEdit;
  XPlaneBrowseBtn: TNewButton;
  SkipPluginCheck: TNewCheckBox;

procedure GetEnvKey(var RootKey: Integer; var SubKey: string);
begin
  if IsAdminInstallMode then
  begin
    RootKey := HKLM;
    SubKey := 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment';
  end
  else
  begin
    RootKey := HKCU;
    SubKey := 'Environment';
  end;
end;

function NeedsAddPath(Param: string): Boolean;
var
  RootKey: Integer;
  SubKey, OrigPath: string;
begin
  GetEnvKey(RootKey, SubKey);
  if not RegQueryStringValue(RootKey, SubKey, 'Path', OrigPath) then
  begin
    Result := True;
    exit;
  end;
  Result := Pos(';' + Uppercase(Param) + ';', ';' + Uppercase(OrigPath) + ';') = 0;
end;

function FormatNewPath(Param: string): string;
var
  RootKey: Integer;
  SubKey, OrigPath, AppDir: string;
begin
  AppDir := ExpandConstant('{app}');
  GetEnvKey(RootKey, SubKey);
  if RegQueryStringValue(RootKey, SubKey, 'Path', OrigPath) and (OrigPath <> '') then
    Result := OrigPath + ';' + AppDir
  else
    Result := AppDir;
end;

function FindFirstXPlane12Dir(): string;
var
  RegistryFile: string;
  Lines: TArrayOfString;
  I: Integer;
  Candidate: string;
begin
  Result := '';
  RegistryFile := ExpandConstant('{localappdata}\x-plane_install_12.txt');
  if not FileExists(RegistryFile) then
    exit;
  if not LoadStringsFromFile(RegistryFile, Lines) then
    exit;
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    Candidate := Trim(Lines[I]);
    if (Candidate <> '') and DirExists(Candidate) and FileExists(AddBackslash(Candidate) + 'X-Plane.exe') then
    begin
      Result := RemoveBackslashUnlessRoot(Candidate);
      exit;
    end;
  end;
end;

procedure XPlaneBrowseClick(Sender: TObject);
var
  Dir: string;
begin
  Dir := Trim(XPlaneDirEdit.Text);
  if BrowseForFolder('Select your top-level X-Plane 12 folder', Dir, False) then
    XPlaneDirEdit.Text := Dir;
end;

procedure SkipPluginCheckClick(Sender: TObject);
begin
  XPlaneDirEdit.Enabled := not SkipPluginCheck.Checked;
  XPlaneBrowseBtn.Enabled := not SkipPluginCheck.Checked;
end;

procedure InitializeWizard();
var
  DescLabel: TNewStaticText;
  DetectedDir: string;
begin
  XPlanePage := CreateCustomPage(
    wpSelectTasks,
    'X-Plane 12 Plugin Installation (Optional)',
    'Optionally install the HCBravo plugin into your X-Plane 12 folder now.'
  );

  DescLabel := TNewStaticText.Create(XPlanePage);
  DescLabel.Parent := XPlanePage.Surface;
  DescLabel.Left := 0;
  DescLabel.Top := 0;
  DescLabel.Width := XPlanePage.SurfaceWidth;
  DescLabel.WordWrap := True;
  DescLabel.Caption := 'Select your top-level X-Plane 12 installation directory. You can also install or update the plugin later from HCBravo Profile Editor or by running hcbravo-install.';

  XPlaneDirEdit := TNewEdit.Create(XPlanePage);
  XPlaneDirEdit.Parent := XPlanePage.Surface;
  XPlaneDirEdit.Left := 0;
  XPlaneDirEdit.Top := DescLabel.Top + DescLabel.Height + ScaleY(12);
  XPlaneDirEdit.Width := XPlanePage.SurfaceWidth - ScaleX(90);

  XPlaneBrowseBtn := TNewButton.Create(XPlanePage);
  XPlaneBrowseBtn.Parent := XPlanePage.Surface;
  XPlaneBrowseBtn.Left := XPlaneDirEdit.Left + XPlaneDirEdit.Width + ScaleX(8);
  XPlaneBrowseBtn.Top := XPlaneDirEdit.Top - ScaleY(2);
  XPlaneBrowseBtn.Width := ScaleX(82);
  XPlaneBrowseBtn.Height := XPlaneDirEdit.Height + ScaleY(4);
  XPlaneBrowseBtn.Caption := 'Browse...';
  XPlaneBrowseBtn.OnClick := @XPlaneBrowseClick;

  SkipPluginCheck := TNewCheckBox.Create(XPlanePage);
  SkipPluginCheck.Parent := XPlanePage.Surface;
  SkipPluginCheck.Left := 0;
  SkipPluginCheck.Top := XPlaneDirEdit.Top + XPlaneDirEdit.Height + ScaleY(12);
  SkipPluginCheck.Width := XPlanePage.SurfaceWidth;
  SkipPluginCheck.Caption := 'Skip plugin installation for now';
  SkipPluginCheck.OnClick := @SkipPluginCheckClick;

  DetectedDir := FindFirstXPlane12Dir();
  if DetectedDir <> '' then
  begin
    XPlaneDirEdit.Text := DetectedDir;
    SkipPluginCheck.Checked := False;
  end
  else
  begin
    SkipPluginCheck.Checked := True;
  end;
  SkipPluginCheckClick(nil);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Dir: string;
begin
  Result := True;
  if CurPageID = XPlanePage.ID then
  begin
    if not SkipPluginCheck.Checked then
    begin
      Dir := Trim(XPlaneDirEdit.Text);
      if Dir = '' then
      begin
        MsgBox('Please choose an X-Plane 12 folder, or check "Skip plugin installation for now".', mbError, MB_OK);
        Result := False;
      end
      else if not DirExists(Dir) then
      begin
        MsgBox('The selected directory does not exist: ' + Dir, mbError, MB_OK);
        Result := False;
      end
      else if (not FileExists(AddBackslash(Dir) + 'X-Plane.exe')) or
              (not DirExists(AddBackslash(Dir) + 'Resources\plugins')) then
      begin
        MsgBox(
          'The selected directory does not appear to be a valid X-Plane 12 installation (missing X-Plane.exe or Resources\plugins): ' + Dir + #13#10 + #13#10 +
          'Please select your top-level X-Plane 12 directory, or check "Skip plugin installation for now".',
          mbError, MB_OK);
        Result := False;
      end;
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Dir: string;
  ResultCode: Integer;
begin
  if (CurStep = ssPostInstall) and (not SkipPluginCheck.Checked) then
  begin
    Dir := Trim(XPlaneDirEdit.Text);
    if Dir <> '' then
    begin
      if not Exec(ExpandConstant('{app}\hcbravo-install.exe'),
                  '--xplane-dir "' + Dir + '"',
                  ExpandConstant('{app}'),
                  SW_HIDE,
                  ewWaitUntilTerminated,
                  ResultCode) or (ResultCode <> 0) then
      begin
        MsgBox(
          'HCBravo was installed, but installing the X-Plane plugin into "' + Dir + '" did not succeed (exit code ' + IntToStr(ResultCode) + ').' + #13#10 + #13#10 +
          'If X-Plane is running, close it and run the plugin installer from HCBravo Profile Editor or via:' + #13#10 +
          'hcbravo-install --xplane-dir "' + Dir + '"',
          mbInformation, MB_OK);
      end;
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  RootKey, P: Integer;
  SubKey, OrigPath, NewPath, AppDir: string;
begin
  if CurUninstallStep = usUninstall then
  begin
    GetEnvKey(RootKey, SubKey);
    if RegQueryStringValue(RootKey, SubKey, 'Path', OrigPath) then
    begin
      AppDir := ExpandConstant('{app}');
      NewPath := OrigPath;
      P := Pos(';' + Uppercase(AppDir) + ';', ';' + Uppercase(NewPath) + ';');
      if P > 0 then
      begin
        if P = 1 then
          Delete(NewPath, 1, Length(AppDir) + 1)
        else
          Delete(NewPath, P - 1, Length(AppDir) + 1);
        RegWriteExpandStringValue(RootKey, SubKey, 'Path', NewPath);
      end;
    end;
  end;
end;
