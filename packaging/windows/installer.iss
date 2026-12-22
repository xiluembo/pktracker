; Compilado pelo CI:
;   iscc /DStageDir=<cmake --install> /DOutputDir=<saída> /DAppVersion=x.y.z /DFlavor=msvc installer.iss
[Setup]
AppId={{6D0B8C3E-5F1A-4B7D-9C2E-8A4F1D3B7E90}
AppName=Pokopia Track Planner
AppVersion={#AppVersion}
DefaultDirName={autopf}\Pokopia Track Planner
DefaultGroupName=Pokopia Track Planner
DisableProgramGroupPage=yes
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=PokopiaTrackPlanner-{#AppVersion}-win64-{#Flavor}-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\bin\PokopiaTrackPlanner.exe

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\Pokopia Track Planner"; Filename: "{app}\bin\PokopiaTrackPlanner.exe"
Name: "{group}\Pokopia Track Planner (Mobile UI)"; Filename: "{app}\bin\PokopiaTrackPlannerMobile.exe"
Name: "{group}\Pokopia MIDI Wizard"; Filename: "{app}\bin\PokopiaMidiWizard.exe"
Name: "{autodesktop}\Pokopia Track Planner"; Filename: "{app}\bin\PokopiaTrackPlanner.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\PokopiaTrackPlanner.exe"; Description: "{cm:LaunchProgram,Pokopia Track Planner}"; Flags: nowait postinstall skipifsilent
