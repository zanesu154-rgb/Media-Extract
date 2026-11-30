# ============================================================
#  package-portable.ps1
#
#  Build a portable (copy-and-run) folder for Media Downloader.
#
#  Result layout:
#    dist\MediaDownloader\
#        YtdlpGuiRelease_2.0.exe
#        yt-dlp.exe / ffmpeg.exe / ffprobe.exe
#        resources\fonts\...
#        Qt6*.dll, platforms\, styles\, ...   (windeployqt)
#
#  Usage (PowerShell, from the repository root):
#    powershell -ExecutionPolicy Bypass -File .\package-portable.ps1
#    powershell -ExecutionPolicy Bypass -File .\package-portable.ps1 -Force
#
#  Notes:
#  * The script only deletes and rebuilds its own output folder
#    (dist\MediaDownloader by default) and asks before doing so.
#  * It never touches source files, downloaded media, or the
#    yt-dlp / ffmpeg / ffprobe files in $ToolsDir.
#  * Prefer a Release build for distribution; a Debug build also
#    works but is larger and needs the debug runtime.
# ============================================================

[CmdletBinding()]
param(
    # Build directory that contains YtdlpGuiRelease_2.0.exe.
    # Leave empty to auto-detect (release first, then debug).
    [string]$BuildDir = "",

    # Output folder (relative to the repository root).
    [string]$OutDir = "dist\MediaDownloader",

    # Qt bin directory that contains windeployqt.exe.
    # Leave empty to auto-detect from CMakeCache.txt or the
    # default Qt 6.8.3 location.
    [string]$QtBinDir = "",

    # Folder that contains yt-dlp.exe / ffmpeg.exe / ffprobe.exe.
    [string]$ToolsDir = "C:\yt-dlp",

    # Do not copy the external tools.
    [switch]$SkipTools,

    # Rebuild the output folder without asking.
    [switch]$Force
)

$ErrorActionPreference = "Stop"

function Write-Step
{
    param([string]$Text)
    Write-Host "[..] $Text" -ForegroundColor Cyan
}

function Write-Ok
{
    param([string]$Text)
    Write-Host "[ok] $Text" -ForegroundColor Green
}

function Write-Note
{
    param([string]$Text)
    Write-Host "[!!] $Text" -ForegroundColor Yellow
}

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $root

$exeName = "YtdlpGuiRelease_2.0.exe"

# ------------------------------------------------------------
# 1. Locate the built executable
# ------------------------------------------------------------

$candidates = @()

if ($BuildDir)
{
    $candidates += $BuildDir
}

$candidates += @(
    "out\build\x64-release",
    "out\build\x64-debug"
)

$buildPath = $null

foreach ($candidate in $candidates)
{
    $probe = Join-Path $candidate $exeName

    if (Test-Path -LiteralPath $probe)
    {
        $buildPath = (Resolve-Path -LiteralPath $candidate).Path
        break
    }
}

if (-not $buildPath)
{
    throw "Could not find $exeName. Build the project first (x64-debug or x64-release)."
}

$sourceExe = Join-Path $buildPath $exeName
$isDebug = $buildPath -match "debug"

Write-Ok "Executable: $sourceExe"

if ($isDebug)
{
    Write-Note "Debug build selected. Release is recommended for a distributable package."
}

# ------------------------------------------------------------
# 2. Prepare the output folder
#
#    Only this generated folder is ever removed, and only after
#    an explicit confirmation (or -Force).
# ------------------------------------------------------------

$outPath = Join-Path $root $OutDir

if (Test-Path -LiteralPath $outPath)
{
    if (-not $Force)
    {
        $answer = Read-Host "Output folder already exists:`n  $outPath`nDelete and rebuild it? (y/N)"

        if ($answer -notmatch "^(y|yes)$")
        {
            throw "Cancelled by user. Nothing was changed."
        }
    }

    Write-Step "Removing old output folder"
    Remove-Item -LiteralPath $outPath -Recurse -Force
}

New-Item -ItemType Directory -Path $outPath -Force | Out-Null
Write-Ok "Output: $outPath"

# ------------------------------------------------------------
# 3. Copy the executable and the font resources
# ------------------------------------------------------------

Copy-Item -LiteralPath $sourceExe -Destination $outPath -Force

$fontsSource = Join-Path $root "resources\fonts"
$fontsTarget = Join-Path $outPath "resources\fonts"

if (Test-Path -LiteralPath $fontsSource)
{
    New-Item -ItemType Directory -Path $fontsTarget -Force | Out-Null

    Get-ChildItem -LiteralPath $fontsSource -File |
        ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $fontsTarget -Force
        }

    Write-Ok "Fonts copied"
}
else
{
    Write-Note "resources\fonts not found; the application will fall back to a system font."
}

# ------------------------------------------------------------
# 4. Collect the Qt runtime with windeployqt
# ------------------------------------------------------------

if (-not $QtBinDir)
{
    # 4a. Read the Qt prefix from CMakeCache.txt when possible.
    $cacheFile = Join-Path $buildPath "CMakeCache.txt"

    if (Test-Path -LiteralPath $cacheFile)
    {
        $match = Select-String -LiteralPath $cacheFile `
            -Pattern '^Qt6_DIR:PATH=(.+)$' |
            Select-Object -First 1

        if ($match)
        {
            $qtDir = $match.Matches[0].Groups[1].Value.Trim()
            $qtPrefix = $qtDir -replace '[/\\]lib[/\\]cmake[/\\]Qt6$', ''

            $candidateBin = Join-Path $qtPrefix "bin"

            if (Test-Path -LiteralPath (Join-Path $candidateBin "windeployqt.exe"))
            {
                $QtBinDir = $candidateBin
            }
        }
    }

    # 4b. Fall back to the default Qt installation.
    if (-not $QtBinDir)
    {
        $defaultQt = "C:\Qt\6.8.3\msvc2022_64\bin"

        if (Test-Path -LiteralPath (Join-Path $defaultQt "windeployqt.exe"))
        {
            $QtBinDir = $defaultQt
        }
    }

    # 4c. Last resort: windeployqt on PATH.
    if (-not $QtBinDir)
    {
        $command = Get-Command "windeployqt.exe" -ErrorAction SilentlyContinue

        if ($command)
        {
            $QtBinDir = Split-Path -Parent $command.Source
        }
    }
}

if (-not $QtBinDir)
{
    throw "windeployqt.exe was not found. Pass -QtBinDir 'C:\Qt\6.8.3\msvc2022_64\bin'."
}

$windeployqt = Join-Path $QtBinDir "windeployqt.exe"

if (-not (Test-Path -LiteralPath $windeployqt))
{
    throw "windeployqt.exe was not found in $QtBinDir"
}

$deployMode = "--release"

if ($isDebug)
{
    $deployMode = "--debug"
}

Write-Step "Running windeployqt ($deployMode)"

& $windeployqt `
    --translations zh_CN `
    $deployMode `
    --dir $outPath `
    (Join-Path $outPath $exeName)

if ($LASTEXITCODE -ne 0)
{
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

Write-Ok "Qt runtime deployed"

# ------------------------------------------------------------
# 5. Copy the external tools
#
#    Both engines look in the application directory first:
#      yt-dlp   -> <app>\yt-dlp.exe
#      ffmpeg   -> <app>\ffmpeg.exe
#      ffprobe  -> <same folder as ffmpeg>
# ------------------------------------------------------------

if (-not $SkipTools)
{
    $toolNames = @("yt-dlp.exe", "ffmpeg.exe", "ffprobe.exe")

    foreach ($tool in $toolNames)
    {
        $sourceTool = Join-Path $ToolsDir $tool

        if (Test-Path -LiteralPath $sourceTool)
        {
            Copy-Item -LiteralPath $sourceTool -Destination $outPath -Force
            Write-Ok "$tool copied"
        }
        else
        {
            Write-Note "$tool not found in $ToolsDir"
        }
    }
}

# ------------------------------------------------------------
# 6. Write a short note for the portable folder
# ------------------------------------------------------------

$usageFile = Join-Path $outPath "README-portable.txt"

$usageText = @"
Media Downloader - portable folder
==================================

Run: YtdlpGuiRelease_2.0.exe

Contents
  YtdlpGuiRelease_2.0.exe   main program
  yt-dlp.exe                video extractor / downloader
  ffmpeg.exe + ffprobe.exe  merge and post-processing
  resources\fonts\          bundled UI font
  *.dll, platforms\, ...    Qt runtime (windeployqt)

Updating yt-dlp
  This folder is writable, so the bundled yt-dlp can update itself:
      yt-dlp.exe -U
  or replace yt-dlp.exe with a newer release manually.
  No administrator rights are required as long as this folder
  is not placed under Program Files.

Moving the folder
  Copy this whole folder to another PC and run the exe.
  Keep all files together; the program looks for the tools in
  its own directory first.

Do not delete media or .part files from your download folder.
"@

Set-Content -LiteralPath $usageFile -Value $usageText -Encoding ASCII
Write-Ok "README-portable.txt written"

# ------------------------------------------------------------
# 7. Summary
# ------------------------------------------------------------

$files = Get-ChildItem -LiteralPath $outPath -Recurse -File
$totalMb = [math]::Round(($files | Measure-Object -Property Length -Sum).Sum / 1MB, 1)

Write-Host ""
Write-Host "Done. $($files.Count) files, $totalMb MB" -ForegroundColor Green
Write-Host "Folder: $outPath" -ForegroundColor Green
