; Inno Setup script for SKUNK. Built by .github/workflows/release.yml:
;   set SKUNK_VERSION=1.0.0, SKUNK_TAG=v1.0.0, SKUNK_SRC=<package folder>, SKUNK_OUT=<output folder>
;   ISCC.exe packaging\windows\skunk.iss
#define Ver GetEnv("SKUNK_VERSION")
#define Tag GetEnv("SKUNK_TAG")
#define Src GetEnv("SKUNK_SRC")
#define Out GetEnv("SKUNK_OUT")

[Setup]
AppId={{6F1C3B2A-8E4D-4A57-9B0C-5D2E7A9F1C34}
AppName=SKUNK
AppVersion={#Ver}
AppVerName=SKUNK {#Ver}
AppPublisher=Studio Doreddo
AppPublisherURL=https://github.com/mackie1985/SKUNK
AppSupportURL=https://github.com/mackie1985/SKUNK/issues
VersionInfoProductName=SKUNK
VersionInfoProductVersion={#Ver}
VersionInfoVersion={#Ver}
VersionInfoCompany=Studio Doreddo
VersionInfoDescription=SKUNK guitar amp simulator installer
VersionInfoCopyright=Copyright (C) 2026 mackie1985 (AGPLv3)
DefaultDirName={autopf}\SKUNK
DisableProgramGroupPage=yes
LicenseFile={#Src}\LICENSE.md
OutputDir={#Out}
OutputBaseFilename=SKUNK-Windows-Setup
UninstallDisplayIcon={app}\SKUNK.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "app";  Description: "SKUNK app (standalone)"; Types: full custom
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: app; Flags: unchecked

[Files]
Source: "{#Src}\SKUNK.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Src}\SKUNK.vst3\*"; DestDir: "{commoncf64}\VST3\SKUNK.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Src}\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Src}\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Src}\INSTALL.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Src}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\SKUNK"; Filename: "{app}\SKUNK.exe"; Components: app
Name: "{autodesktop}\SKUNK"; Filename: "{app}\SKUNK.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\SKUNK.exe"; Description: "{cm:LaunchProgram,SKUNK}"; Flags: nowait postinstall skipifsilent; Components: app

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\SKUNK.vst3"
