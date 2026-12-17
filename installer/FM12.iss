; FM12 Drums - Windows installer (Inno Setup 6)
; Build:  ISCC.exe /DMyAppVersion=0.2.0 installer\FM12.iss
; Expects the Release build in build\FM12Drums_artefacts\Release

#ifndef MyAppVersion
  #define MyAppVersion "0.2.0"
#endif
#define MyAppName      "FM12 Drums"
#define MyPublisher    "Alien Enterprise"
#define BuildDir       "..\build\FM12Drums_artefacts\Release"

[Setup]
AppId={{21A5CA95-BEFE-42EC-8C14-18B397345604}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyPublisher}
DefaultDirName={autopf}\{#MyPublisher}\{#MyAppName}
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=FM12-Drums-{#MyAppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppName}.exe

[Messages]
SelectDirLabel3=Setup will put the FM12 Drums standalone app and the uninstaller in this folder. (You choose the VST3 folder on a later page.)

[Types]
Name: "full";   Description: "VST3 plug-in + standalone app"
Name: "vst3";   Description: "VST3 plug-in only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-in";           Types: full vst3 custom
Name: "standalone"; Description: "Standalone application"; Types: full

[Files]
Source: "{#BuildDir}\VST3\{#MyAppName}.vst3\*"; DestDir: "{code:GetVST3Dir}\{#MyAppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\{#MyAppName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion isreadme

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppName}.exe"; Components: standalone

[Code]
var
  VST3Page: TInputDirWizardPage;

procedure InitializeWizard;
begin
  VST3Page := CreateInputDirPage(wpSelectComponents,
    'VST3 Plug-in Location',
    'Where should the FM12 Drums VST3 be installed?',
    'Most DAWs scan the standard Common Files\VST3 folder. If yours uses a ' +
    'different plug-in folder, click Browse and choose it, then click Next.',
    False, '');
  VST3Page.Add('VST3 folder:');
  VST3Page.Values[0] := GetPreviousData('VST3Dir', ExpandConstant('{commoncf64}\VST3'));
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'VST3Dir', VST3Page.Values[0]);
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = VST3Page.ID) and not WizardIsComponentSelected('vst3');
end;

function GetVST3Dir(Param: String): String;
begin
  Result := VST3Page.Values[0];
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoTypeInfo + NewLine + NewLine + MemoComponentsInfo + NewLine + NewLine;
  if WizardIsComponentSelected('vst3') then
    Result := Result + 'VST3 plug-in folder:' + NewLine + Space + VST3Page.Values[0] + NewLine + NewLine;
  Result := Result + MemoDirInfo;
end;
