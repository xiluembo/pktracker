; Copyright (C) 2026 Push X! <pushx.br@gmail.com>
; SPDX-License-Identifier: GPL-3.0-or-later

; Compiled by CI:
;   iscc /DStageDir=<cmake --install prefix> /DOutputDir=<output dir> /DAppVersion=x.y.z /DFlavor=msvc installer.iss
[Setup]
AppId={{6D0B8C3E-5F1A-4B7D-9C2E-8A4F1D3B7E90}
AppName=Railtune
AppVersion={#AppVersion}
DefaultDirName={autopf}\Railtune
DefaultGroupName=Railtune
DisableProgramGroupPage=yes
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=Railtune-{#AppVersion}-win64-{#Flavor}-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\bin\Railtune.exe
SetupIconFile=..\icons\app.ico

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\Railtune"; Filename: "{app}\bin\Railtune.exe"
Name: "{group}\Railtune (Mobile UI)"; Filename: "{app}\bin\RailtuneMobile.exe"
Name: "{autodesktop}\Railtune"; Filename: "{app}\bin\Railtune.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\Railtune.exe"; Description: "{cm:LaunchProgram,Railtune}"; Flags: nowait postinstall skipifsilent
