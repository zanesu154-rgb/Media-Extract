; ============================================================
;  Media Downloader - Inno Setup script
;
;  Do not compile this file directly. Use:
;      powershell -ExecutionPolicy Bypass -File ..\build-installer.ps1
;
;  The build script sets these environment variables:
;      MD_APP_VERSION   application version, e.g. 0.5.2
;      MD_SOURCE_DIR    absolute path of the staged portable folder
;      MD_OUTPUT_DIR    absolute path for the generated setup.exe
;
;  Default install location is per-user
;      %LOCALAPPDATA%\Programs\MediaDownloader
;  so no administrator rights are needed and the bundled
;  yt-dlp.exe can still update itself with "yt-dlp.exe -U".
; ============================================================

#define MyAppName "Media Downloader"
#define MyAppExeName "YtdlpGuiRelease_2.0.exe"
#define MyAppVersion GetEnv("MD_APP_VERSION")
#define MySourceDir GetEnv("MD_SOURCE_DIR")
#define MyOutputDir GetEnv("MD_OUTPUT_DIR")

[Setup]
; Fixed application id: upgrades reuse the same install entry.
AppId={{7F3C1E52-9A4B-4C6D-8E21-5B0A9D3C7F14}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher=Media Downloader
DefaultDirName={localappdata}\Programs\MediaDownloader
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir={#MyOutputDir}
OutputBaseFilename=MediaDownloader-Setup-{#MyAppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; "x64" works on every Inno Setup 6.x; switch to "x64compatible"
; only if you require Inno Setup 6.3 or newer.
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}
; Ask running instances to close before replacing files.
CloseApplications=yes
RestartApplications=no
SetupLogging=yes

[Languages]
; ChineseSimplified.isl is not shipped with Inno Setup by default.
; To get a Chinese installer UI, download it from the Inno Setup
; translations page, put it in the compiler's Languages folder,
; then replace the line below with:
;   Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
; Everything produced by package-portable.ps1:
; main exe, yt-dlp.exe, ffmpeg.exe, ffprobe.exe,
; resources\fonts\, and the Qt runtime from windeployqt.
Source: "{#MySourceDir}\*"; DestDir: "{app}"; Excludes: "README-portable.txt"; Flags: ignoreversion recursesubdirs createallsubdirs

Source: "{#SourcePath}\THIRD-PARTY-NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent

; No [UninstallDelete] entries on purpose:
; the uninstaller only removes files it installed, and never
; touches the user's download folder, media files or .part files.
