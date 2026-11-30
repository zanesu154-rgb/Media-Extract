@echo off
setlocal
set "BUILD=%~dp0..\out\build\x64-debug"
set "QT=C:\Qt\6.8.3\msvc2022_64\bin"
set "GUI=YtdlpGuiRelease_2.0.exe"
if not exist "%BUILD%\%GUI%" goto failed
if not exist "%QT%\Qt6Widgetsd.dll" goto failed
if /i "%~1"=="--home-bilibili-candidate-download" goto public_candidate
if /i "%~1"=="--home-candidate-download" goto offline_candidate
set "EXPANSION="
if /i "%~1"=="--expand" set "EXPANSION=--r08-offline-expand"
if /i "%~1"=="--home-expand" set "EXPANSION=--r08-home-expand"
if /i "%~1"=="--home-candidates" set "EXPANSION=--r08-home-candidates"
if defined EXPANSION (
    if not "%~2"=="" goto failed
    if not exist "%BUILD%\r08_offline_expansion_fixture.exe" goto failed
    set "PATH=%QT%;%PATH%"
    start "" /wait "%BUILD%\%GUI%" %EXPANSION%
    if errorlevel 1 goto failed
    exit /b 0
)
if /i "%~1"=="--home-public" goto public_metadata
if not exist "%BUILD%\controlled-process\yt-dlp.exe" goto failed
:choose
set "RUN=%~dp0..\out\r08-test-output\offline-playlist\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%\output" || goto failed
copy /y "%BUILD%\%GUI%" "%RUN%\%GUI%" >nul || goto failed
copy /y "%BUILD%\controlled-process\yt-dlp.exe" "%RUN%\yt-dlp.exe" >nul || goto failed
type nul > "%RUN%\output\controlled-test.permission" || goto failed
set "PATH=%QT%;%PATH%"
if /i "%~1"=="--batch-publish" (
    if not "%~2"=="" goto failed
    mkdir "%RUN%\output\final" || goto failed
    echo Synthetic output: "%RUN%\output"
    start "" /wait "%RUN%\%GUI%" --r08-offline-batch-publish
) else if /i "%~1"=="--batch-transfer" (
    echo Synthetic output: "%RUN%\output"
    start "" /wait "%RUN%\%GUI%" --r08-offline-batch-transfer
) else (
    if not "%~1"=="" goto failed
    start "" /wait "%RUN%\%GUI%" --r08-offline-playlist
)
if errorlevel 1 goto failed
exit /b 0
:public_metadata
if not "%~2"=="" goto failed
set "TOOL=C:\yt-dlp\yt-dlp.exe"
if not exist "%TOOL%" goto failed
:choose_public
set "RUN=%~dp0..\out\r08-test-output\public-metadata\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose_public
mkdir "%RUN%" || goto failed
copy /y "%BUILD%\%GUI%" "%RUN%\%GUI%" >nul || goto failed
copy /y "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
type nul > "%RUN%\public-metadata.permission" || goto failed
set "PATH=%QT%;%PATH%"
echo Metadata trial folder: "%RUN%"
start "" /wait "%RUN%\%GUI%" --r08-home-expand-public
if errorlevel 1 goto failed
exit /b 0
:offline_candidate
if not "%~2"=="" goto failed
if not exist "%BUILD%\r08_offline_expansion_fixture.exe" goto failed
:choose_offline_candidate
set "RUN=%~dp0..\out\r08-test-output\offline-candidate\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose_offline_candidate
mkdir "%RUN%\output" || goto failed
copy /y "%BUILD%\%GUI%" "%RUN%\%GUI%" >nul || goto failed
copy /y "%BUILD%\r08_offline_expansion_fixture.exe" "%RUN%\r08_offline_expansion_fixture.exe" >nul || goto failed
set "PATH=%QT%;%PATH%"
echo Candidate output parent: "%RUN%\output"
start "" /wait "%RUN%\%GUI%" --r08-home-candidate-download
if errorlevel 1 goto failed
exit /b 0
:public_candidate
if not "%~2"=="" goto failed
set "TOOL=C:\yt-dlp\yt-dlp.exe"
if not exist "%TOOL%" goto failed
:choose_candidate
set "RUN=%~dp0..\out\r08-test-output\public-candidate\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose_candidate
mkdir "%RUN%\output" || goto failed
copy /y "%BUILD%\%GUI%" "%RUN%\%GUI%" >nul || goto failed
copy /y "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
type nul > "%RUN%\public-candidate.permission" || goto failed
set "PATH=%QT%;%PATH%"
echo Candidate trial folder: "%RUN%"
start "" /wait "%RUN%\%GUI%" --r08-home-bilibili-candidate-download
if errorlevel 1 goto failed
exit /b 0
:failed
echo Debug trial could not start. Check the Debug build and local trial tool. 1>&2
exit /b 1
