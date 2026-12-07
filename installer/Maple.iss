[Setup]
AppName=Maple
AppVersion=1.2.0
AppPublisher=Hanging Puppet Audio
DefaultDirName={autopf64}\Hanging Puppet Audio\Maple
DefaultGroupName=Hanging Puppet Audio\Maple
OutputDir=..\installer_out
OutputBaseFilename=Maple-1.2.0-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes

[Components]
Name: "vst3"; Description: "VST3 Plugin (64-bit)"; Types: full compact custom
Name: "clap"; Description: "CLAP Plugin (64-bit)"; Types: full compact custom
Name: "presets"; Description: "Factory Presets"; Types: full compact custom
Name: "docs"; Description: "User Manual (PDF)"; Types: full custom

[Files]
; VST3 bundle (recursive copy of the .vst3 folder)
Source: "..\build\Maple_artefacts\Release\VST3\Maple.vst3\*"; DestDir: "{commoncf64}\VST3\Hanging Puppet Audio\Maple.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

; CLAP plugin (single .clap binary)
Source: "..\build\Maple_artefacts\Release\CLAP\Maple.clap"; DestDir: "{commoncf64}\CLAP\Hanging Puppet Audio"; Components: clap; Flags: ignoreversion

; Factory XML presets -> Documents\VST3 Presets\Hanging Puppet Audio\Maple
Source: "..\Presets\*.xml"; DestDir: "{userdocs}\VST3 Presets\Hanging Puppet Audio\Maple"; Components: presets; Flags: onlyifdoesntexist

; User Manual -> Program Files\Hanging Puppet Audio\Maple
Source: "..\docs\Maple User Manual.pdf"; DestDir: "{app}"; Components: docs; Flags: ignoreversion

[Run]
Filename: "{app}\Maple User Manual.pdf"; Description: "Open User Manual"; Components: docs; Flags: postinstall shellexec skipifsilent unchecked