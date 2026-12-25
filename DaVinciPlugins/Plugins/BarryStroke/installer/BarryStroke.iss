; BarryStroke installer - Inno Setup 6.
;
; Built in CI by .github/workflows/release.yml, which passes Version, SourceDir
; and OutputDir on the command line. The defaults below let you compile this by
; hand after build-install.bat has staged the bundle.
;
; Inno Setup cannot cross-compile: it writes a real PE executable, so this has to
; run on Windows. There is no way to produce the .exe from Linux or macOS.

#ifndef Version
  #define Version "2.1.4"
#endif
#ifndef SourceDir
  #define SourceDir "..\build\bundle"
#endif
#ifndef OutputDir
  #define OutputDir ".."
#endif

#define AppName "BarryStroke"
#define AppUrl "https://github.com/Barry1169/BarryStroke"
#define BundleName "BarryStroke.ofx.bundle"

; ---------------------------------------------------------------------------
; There is deliberately NO compile-time guard here any more.
;
; The previous one called ExpandConstant('{#SourceDir}\...') from
; InitializeSetup(). {#SourceDir} is an ISPP #define, so the build machine's path
; is frozen into the .exe as a literal string and ExpandConstant leaves it alone.
; A release built on a GitHub runner therefore told every user that their plugin
; was missing from D:\a\BarryStroke\... - a folder on the build server.
;
; The [Files] Source below is the real compile-time check: if the bundle is not
; there, ISCC has nothing to copy and fails at build time, which is where this
; belongs and where CI can see it. What Setup cannot know at build time is whether
; the file reached the USER'S disk, and that is checked after install, below.
; ---------------------------------------------------------------------------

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
; at the installer's own uninstaller.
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

; The same instructions the zip carries, put next to the plugin. Someone who
; forgets how this works in six months should not have to find the repository.
; A relative Source: path resolves against the directory holding this .iss, which
; is the documented behaviour - no preprocessor variable needed, and this project
; has been bitten twice by unverified ISPP constructs.
Source: "README-Windows.txt"; DestDir: "{app}\{#BundleName}"; DestName: "READ-ME-FIRST.txt"; Flags: ignoreversion

[InstallDelete]
; Clear the previous copy before laying down the new one, so an upgrade cannot
; leave a stale .ofx behind that the host might load instead.
Type: filesandordirs; Name: "{app}\{#BundleName}"

[Run]
; Hosts read the plug-in folder at startup, so there is nothing to launch.
Filename: "{#AppUrl}#install"; Flags: shellexec nowait postinstall skipifsilent; Description: "Open the install notes"

[Code]
// ---------------------------------------------------------------------------
// Post-install check: what Setup actually wrote has to be there.
//
// This looks at {app} - a path on the user's own machine - which is the only
// thing that is meaningful while Setup is running. It cannot use {#SourceDir},
// because that is a build-machine path frozen at compile time.
//
// It raises rather than warns: if the plugin did not land, Setup rolls the
// install back and the user is left with nothing rather than with a broken
// half-install that Resolve silently ignores.
//
// Every #13#10 lives inside a single string literal on its own line. ISPP treats
// a line starting with '#' as a preprocessor directive, so a continued line that
// BEGINS with #13 fails with "Unknown preprocessor directive" - which is exactly
// how the first version of this failed at compile time.
// ---------------------------------------------------------------------------
procedure CurStepChanged(CurStep: TSetupStep);
var
  OfxPath: String;
  Msg: String;
begin
  if CurStep = ssPostInstall then
  begin
    OfxPath := ExpandConstant('{app}\{#BundleName}\Contents\Win64\BarryStroke.ofx');
    if not FileExists(OfxPath) then
    begin
      Msg := 'The plug-in could not be written to:';
      Msg := Msg + #13#10 + OfxPath + #13#10#13#10;
      Msg := Msg + 'DaVinci Resolve will not see it, so the install has been rolled back.';
      Msg := Msg + ' Try again as Administrator, and check that antivirus software';
      Msg := Msg + ' has not quarantined the file.';
      RaiseException(Msg);
    end;
  end;
end;
