; Per-user installer for LarpGuess (no admin rights needed).
; Built by .github/workflows/build.yml: ISCC /DAppVersion=x.y.z windows\installer.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
AppId=nivalox.larpguess
AppName=LarpGuess
AppVersion={#AppVersion}
AppPublisher=nivalox
AppPublisherURL=https://github.com/nivalox/larpguess
DefaultDirName={localappdata}\Programs\LarpGuess
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ChangesEnvironment=yes
OutputDir=..\dist
OutputBaseFilename=LarpGuess-Setup-{#AppVersion}

[Files]
Source: "..\build\larpguess.exe"; DestDir: "{app}"
Source: "..\build\larpguess.exe"; DestDir: "{app}"; DestName: "larp.exe"
Source: "..\LICENSE"; DestDir: "{app}"
Source: "..\LICENSE.outguess"; DestDir: "{app}"
Source: "..\docs\vendor\LICENSE.golay"; DestDir: "{app}"
Source: "..\src\jpeglib\README"; DestDir: "{app}"; DestName: "README.libjpeg"
Source: "..\src\jpeglib\README.md"; DestDir: "{app}"; DestName: "README.jpeglib.md"
Source: "..\README.md"; DestDir: "{app}"
Source: "..\docs\DOCUMENTATION.md"; DestDir: "{app}"

[Icons]
Name: "{autoprograms}\LarpGuess"; Filename: "{cmd}"; Parameters: "/k """"{app}\larpguess.exe"" menu"""

[Registry]
Root: HKCU; Subkey: "Environment"; ValueType: expandsz; ValueName: "Path"; ValueData: "{olddata};{app}"; Check: NeedsPath

[Code]
function NeedsPath: Boolean;
var P: String;
begin
  if not RegQueryStringValue(HKCU, 'Environment', 'Path', P) then P := '';
  Result := Pos(';' + Uppercase(ExpandConstant('{app}')) + ';', ';' + Uppercase(P) + ';') = 0;
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var P: String;
begin
  if (Step = usPostUninstall) and RegQueryStringValue(HKCU, 'Environment', 'Path', P) then
  begin
    StringChangeEx(P, ';' + ExpandConstant('{app}'), '', True);
    RegWriteExpandStringValue(HKCU, 'Environment', 'Path', P);
  end;
end;
