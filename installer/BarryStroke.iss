; BarryStroke installer - Inno Setup 6.
;
; Built in CI by .github/workflows/release.yml, which passes Version, SourceDir
; and OutputDir on the command line. The defaults below let you compile this by
; hand after build-install.bat has staged the bundle.
;
; Inno Setup cannot cross-compile: it writes a real PE executable, so this has to
; run on Windows. There is no way to produce the .exe from Linux or macOS.

#ifndef Version
  #define Version "2.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\bundle"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define AppName "BarryStroke"
#define AppUrl "https://github.com/Barry1169/BarryStroke"
#define BundleName "BarryStroke.ofx.bundle"

[Setup]
; A stable AppId is what lets a new version replace an old one instead of
; stacking a second copy into the plug-in folder.
AppId={{9032BC44-23C1-4B12-A217-FD87EEC35976}
AppName={#AppName}
AppVersion={#Version}
AppVerName={#AppName} {#Version}
AppPublisher=BarryStroke
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
DefaultDirName={commoncf}\OFX\Plugins
; No folder picker: the OFX plug-in folder is fixed, and letting someone change
; it is how a plug-in ends up somewhere the host never looks.
DisableDirPage=yes
DisableProgramGroupPage=yes
; {commoncf} is C:\Program Files\Common Files, which needs admin.
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=BarryStroke_{#Version}_Setup
SetupIconFile=icon.ico
; A bare .ofx is a DLL and has no icon of its own, so the uninstall entry points
; at the installer's icon rather than at a file with none.
UninstallDisplayIcon={app}\unins000.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; The .ofx is a DLL the host loads; there is nothing to register with the OS.
ChangesAssociations=no
UninstallDisplayName={#AppName} {#Version}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; The whole bundle, keeping its layout: Contents\Win64\BarryStroke.ofx plus the
; Info.plist that makes it a bundle rather than a bare DLL.
Source: "{#SourceDir}\{#BundleName}\*"; DestDir: "{app}\{#BundleName}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; Clear the previous copy before laying down the new one, so an upgrade cannot
; leave a stale .ofx behind that the host might load instead.
Type: filesandordirs; Name: "{app}\{#BundleName}"

[Run]
; Hosts read the plug-in folder at startup, so there is nothing to launch.
Filename: "{#AppUrl}#install"; Flags: shellexec nowait postinstall skipifsilent; Description: "Open the install notes"

[Code]
// ---------------------------------------------------------------------------
// Guard: the bundle has to actually contain the .ofx, or the installer would
// happily place an empty folder and the user would report "it doesn't show up".
// Better to fail at build time than to ship that.
// ---------------------------------------------------------------------------
function InitializeSetup(): Boolean;
begin
  Result := True;
  if not FileExists(ExpandConstant('{#SourceDir}\{#BundleName}\Contents\Win64\BarryStroke.ofx')) then
  begin
    MsgBox('BarryStroke.ofx is missing from the bundle at:' + #13#10 +
           ExpandConstant('{#SourceDir}\{#BundleName}\Contents\Win64\') + #13#10#13#10 +
           'Run build-install.bat first - it builds and stages the bundle.', mbError, MB_OK);
    Result := False;
  end;
end;
