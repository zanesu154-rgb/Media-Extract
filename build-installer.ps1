# ============================================================
#  build-installer.ps1
#
#  Stage the portable folder, then compile it into a single
#  Windows installer: dist\MediaDownloader-Setup-<version>.exe
#
#  Usage (PowerShell, repository root):
#    powershell -ExecutionPolicy Bypass -File .\build-installer.ps1
#    powershell -ExecutionPolicy Bypass -File .\build-installer.ps1 -Force
#    powershell -ExecutionPolicy Bypass -File .\build-installer.ps1 -SkipStage
#
#  Requirements:
#    * Inno Setup 6 (ISCC.exe). winget install JRSoftware.InnoSetup
#    * A built executable (x64-release preferred, x64-debug also works)
#    * yt-dlp.exe / ffmpeg.exe / ffprobe.exe in C:\yt-dlp
#      (override with -ToolsDir)
#
#  The script does not modify the project sources, the download
#  folder, or the tool files; it only writes into dist\.
# ============================================================

[CmdletBinding()]
param(
    # Skip re-staging and reuse the existing dist\MediaDownloader.
    [switch]$SkipStage,

    # Override the version; by default it is read from CMakeLists.txt.
    [string]$Version = "",

    [string]$ToolsDir = "C:\yt-dlp",

    # Rebuild the staged folder without asking.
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

# ------------------------------------------------------------
# 1. Determine the application version
# ------------------------------------------------------------

if (-not $Version)
{
    $cmakeFile = Join-Path $root "CMakeLists.txt"

    if (Test-Path -LiteralPath $cmakeFile)
    {
        $match = Select-String -LiteralPath $cmakeFile `
            -Pattern 'VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)' |
            Select-Object -First 1

        if ($match)
        {
            $Version = $match.Matches[0].Groups[1].Value
        }
    }
}

if (-not $Version)
{
    $Version = "0.5.2"
    Write-Note "Version not found in CMakeLists.txt; using $Version"
}

Write-Ok "Application version: $Version"

# ------------------------------------------------------------
# 2. Stage the portable folder
# ------------------------------------------------------------

$distDir = Join-Path $root "dist\MediaDownloader"
$packageScript = Join-Path $root "package-portable.ps1"

if ($SkipStage)
{
    if (-not (Test-Path -LiteralPath (Join-Path $distDir "YtdlpGuiRelease_2.0.exe")))
    {
        throw "-SkipStage was given, but $distDir does not contain the executable. Run package-portable.ps1 first."
    }

    Write-Ok "Reusing staged folder: $distDir"
}
else
{
    if (-not (Test-Path -LiteralPath $packageScript))
    {
        throw "package-portable.ps1 was not found next to this script."
    }

    Write-Step "Staging the portable folder"

    $stageArguments = @{ ToolsDir = $ToolsDir }

    if ($Force)
    {
        $stageArguments['Force'] = $true
    }

    & $packageScript @stageArguments

    if (-not (Test-Path -LiteralPath (Join-Path $distDir "YtdlpGuiRelease_2.0.exe")))
    {
        throw "Staging failed: $distDir does not contain the executable."
    }
}

# ------------------------------------------------------------
# 3. Locate Inno Setup's command line compiler
# ------------------------------------------------------------

$isccCandidates = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
)

if ($env:LOCALAPPDATA)
{
    $isccCandidates += (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
}

$iscc = $null

foreach ($candidate in $isccCandidates)
{
    if ($candidate -and (Test-Path -LiteralPath $candidate))
    {
        $iscc = $candidate
        break
    }
}

if (-not $iscc)
{
    $command = Get-Command "ISCC.exe" -ErrorAction SilentlyContinue

    if ($command)
    {
        $iscc = $command.Source
    }
}

if (-not $iscc)
{
    throw @"
Inno Setup was not found (ISCC.exe).

Install it first, for example:
    winget install JRSoftware.InnoSetup
or download it from:
    https://jrsoftware.org/isdl.php

Then run this script again.
"@
}

Write-Ok "Inno Setup: $iscc"

# ------------------------------------------------------------
# 4. Compile the installer
# ------------------------------------------------------------

$issFile = Join-Path $root "installer\setup.iss"

if (-not (Test-Path -LiteralPath $issFile))
{
    throw "installer\setup.iss was not found."
}

$outputDir = Join-Path $root "dist"
$sourceDir = (Resolve-Path -LiteralPath $distDir).Path

$env:MD_APP_VERSION = $Version
$env:MD_SOURCE_DIR = $sourceDir
$env:MD_OUTPUT_DIR = $outputDir

Write-Step "Compiling installer"

& $iscc $issFile

if ($LASTEXITCODE -ne 0)
{
    throw "ISCC failed with exit code $LASTEXITCODE"
}

# ------------------------------------------------------------
# 5. Verify the result
# ------------------------------------------------------------

$setupFile = Join-Path $outputDir "MediaDownloader-Setup-$Version.exe"

if (-not (Test-Path -LiteralPath $setupFile))
{
    throw "ISCC reported success, but $setupFile does not exist."
}

$sizeMb = [math]::Round((Get-Item -LiteralPath $setupFile).Length / 1MB, 1)

Write-Host ""
Write-Host "Installer ready: $setupFile" -ForegroundColor Green
Write-Host "Size: $sizeMb MB" -ForegroundColor Green
Write-Host ""
Write-Host "Default install location: %LOCALAPPDATA%\Programs\MediaDownloader" -ForegroundColor Green
Write-Host "No administrator rights required; yt-dlp can still self-update." -ForegroundColor Green
