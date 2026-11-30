[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDir,
    [Parameter(Mandatory)][string]$QtBinDir,
    [Parameter(Mandatory)][string]$IsccPath
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = (Resolve-Path -LiteralPath (Join-Path $root $BuildDir)).Path
$exeName = 'YtdlpGuiRelease_2.0.exe'
$sourceExe = Join-Path $build $exeName
if (!(Test-Path -LiteralPath $sourceExe -PathType Leaf)) { throw "Missing $sourceExe" }
$cache = Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
if ($cache -notmatch '(?m)^CMAKE_BUILD_TYPE:STRING=Release\s*$') { throw 'A Release build is required' }
$cmake = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if ($cmake -notmatch '(?s)project\(YtdlpGuiRelease_2\.0\s+VERSION\s+(\d+\.\d+\.\d+)') { throw 'Cannot determine project version' }
$version = $Matches[1]
if ($env:GITHUB_REF_TYPE -eq 'tag' -and $env:GITHUB_REF_NAME -notmatch ('^v' + [regex]::Escape($version) + '([-.].+)?$')) {
    throw "Tag must match CMake version $version"
}
$stage = Join-Path $root 'out/ci-stage/MediaDownloader'
$output = Join-Path $root 'out/ci-release'
# Fresh, dedicated CI directories only; never delete or replace existing output.
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $output)) { throw 'CI output already exists; use a fresh runner/workspace' }
New-Item -ItemType Directory -Path $stage, $output | Out-Null
Copy-Item -LiteralPath $sourceExe -Destination $stage
Copy-Item -LiteralPath (Join-Path $root 'resources') -Destination $stage -Recurse
Copy-Item -LiteralPath (Join-Path $root 'installer/THIRD-PARTY-NOTICES.txt') -Destination $stage
$deploy = Join-Path $QtBinDir 'windeployqt.exe'
if (!(Test-Path -LiteralPath $deploy -PathType Leaf)) { throw 'windeployqt.exe not found' }
& $deploy --release --compiler-runtime --no-opengl-sw --no-system-d3d-compiler --translations zh_CN --dir $stage (Join-Path $stage $exeName)
if ($LASTEXITCODE) { throw "windeployqt failed: $LASTEXITCODE" }
foreach ($relative in @($exeName, 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll', 'platforms/qwindows.dll', 'resources/fonts/NotoSansSC[wght].ttf', 'resources/fonts/OFL.txt')) {
    if (!(Test-Path -LiteralPath (Join-Path $stage $relative) -PathType Leaf)) { throw "Missing packaged file: $relative" }
}
$licenses = Join-Path $stage 'licenses/Qt'
New-Item -ItemType Directory -Path $licenses | Out-Null
foreach ($license in @('LGPL-3.0-only.txt', 'GPL-3.0-only.txt')) {
    Invoke-WebRequest -Uri "https://raw.githubusercontent.com/qt/qtbase/v6.8.3/LICENSES/$license" -OutFile (Join-Path $licenses $license)
}
@'
Media Downloader - Windows x64 Release

Run YtdlpGuiRelease_2.0.exe. Keep the complete folder together.
Qt DLLs, platform plugin, compiler runtime and UI font are included.

External download tools are NOT included in this application-runtime package.
Obtain yt-dlp.exe from https://github.com/yt-dlp/yt-dlp/releases
and ffmpeg.exe + ffprobe.exe from https://ffmpeg.org/download.html
Place all three next to YtdlpGuiRelease_2.0.exe, or configure them on PATH.
Media downloads require those tools. Do not copy credentials from another user.

This is an unsigned preview build. Debug-only history and collection trials
are not enabled in Release. Native desktop acceptance is still pending.

Qt 6.8.3 is dynamically linked under LGPLv3. You may replace its DLLs
with compatible modified versions. Licenses: licenses/Qt.
Corresponding Qt source:
https://download.qt.io/archive/qt/6.8/6.8.3/submodules/
Font license: resources/fonts/OFL.txt.
'@ | Set-Content -LiteralPath (Join-Path $stage 'README-runtime.txt') -Encoding utf8
$archive = Join-Path $output "MediaDownloader-$version-windows-x64.zip"
Compress-Archive -LiteralPath $stage -DestinationPath $archive
Copy-Item -LiteralPath $sourceExe -Destination $output
$env:MD_APP_VERSION = $version
$env:MD_SOURCE_DIR = $stage
$env:MD_OUTPUT_DIR = $output
& $IsccPath (Join-Path $root 'installer/setup.iss')
if ($LASTEXITCODE) { throw "Inno Setup failed: $LASTEXITCODE" }
$installer = Join-Path $output "MediaDownloader-Setup-$version.exe"
if (!(Test-Path -LiteralPath $installer -PathType Leaf)) { throw 'Installer was not produced' }
Get-ChildItem -LiteralPath $output -File | Sort-Object Name | ForEach-Object {
    $hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $($_.Name)"
} | Set-Content -LiteralPath (Join-Path $output 'SHA256SUMS.txt') -Encoding ascii
