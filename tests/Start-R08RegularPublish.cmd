@echo off
setlocal
set "MODE=--r08-regular-publish-fixture"
set "MARKER=regular-fixture.permission"
set "RUNBASE=r08-regular-fixture"
if /i "%~1"=="--field" (
    set "MODE=--r08-regular-publish-field"
    set "MARKER=regular-field.permission"
    set "RUNBASE=r08-regular-field"
) else if /i "%~1"=="--candidates" (
    set "MODE=--r08-regular-candidate-fixture"
    set "RUNBASE=r08-regular-candidate"
) else if /i "%~1"=="--public-candidates" (
    set "MODE=--r08-regular-candidate-public"
    set "RUNBASE=r08-regular-public-candidate"
) else if not "%~1"=="" exit /b 1
if not "%~2"=="" exit /b 1
set "BUILD=%~dp0..\out\build\x64-debug"
set "QT=C:\Qt\6.8.3\msvc2022_64\bin"
set "APP=YtdlpGuiRelease_2.0.exe"
if not exist "%BUILD%\%APP%" goto failed
set "TOOL=%BUILD%\controlled-process\yt-dlp.exe"
if /i "%~1"=="--field" set "TOOL=C:\yt-dlp\yt-dlp.exe"
if not exist "%TOOL%" goto failed
if not exist "%QT%\Qt6Widgetsd.dll" goto failed
:choose
set "RUN=%~dp0..\out\r08-test-output\%RUNBASE%\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%\legacy" || goto failed
mkdir "%RUN%\trial-temp" || goto failed
copy /y "%BUILD%\%APP%" "%RUN%\%APP%" >nul || goto failed
copy /y "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
type nul > "%RUN%\%MARKER%" || goto failed
if /i "%~1"=="--candidates" (
    mkdir "%RUN%\candidate-output" || goto failed
    copy /y "%BUILD%\r08_offline_expansion_fixture.exe" "%RUN%\r08_offline_expansion_fixture.exe" >nul || goto failed
    echo Candidate output parent: "%RUN%\candidate-output"
)
set "R08_CANDIDATE_COEXISTENCE="
if /i "%~1"=="--public-candidates" (
    set "R08_CANDIDATE_COEXISTENCE=1"
    mkdir "%RUN%\candidate-output" || goto failed
    mkdir "%RUN%\public-tool" || goto failed
    copy /y "C:\yt-dlp\yt-dlp.exe" "%RUN%\public-tool\yt-dlp.exe" >nul || goto failed
    type nul > "%RUN%\public-tool\public-candidate.permission" || goto failed
    echo Candidate output parent: "%RUN%\candidate-output"
)
set "PATH=%QT%;%PATH%"
if /i "%~1"=="--field" (set "R08_FAST_FIXTURE=") else (set "R08_FAST_FIXTURE=1")
echo Legacy output: "%RUN%\legacy"
echo Trial output parent: "%RUN%\trial-temp"
start "" /wait "%RUN%\%APP%" %MODE%
if errorlevel 1 goto failed
exit /b 0
:failed
echo R08 regular-home fixture did not start. Check x64-debug and Qt. 1>&2
exit /b 1
