@echo off
setlocal
set "MODE=--r08-public-batch-transfer"
if /i "%~1"=="--shared-output" (set "MODE=--r08-public-batch-shared") else if /i "%~1"=="--home-trial" (set "MODE=--r08-home-batch-trial") else if /i "%~1"=="--home-publish" (set "MODE=--r08-home-batch-publish") else if /i "%~1"=="--existing-publish" (set "MODE=--r08-home-existing-publish") else if /i "%~1"=="--optional-publish" (set "MODE=--r08-home-optional-publish") else if not "%~1"=="" goto failed
if not "%~2"=="" goto failed
set "BUILD=%~dp0..\out\build\x64-debug"
set "QT=C:\Qt\6.8.3\msvc2022_64\bin"
set "TOOL=C:\yt-dlp\yt-dlp.exe"
set "APP=YtdlpGuiRelease_2.0.exe"
if not exist "%BUILD%\%APP%" goto failed
if not exist "%QT%\Qt6Widgetsd.dll" goto failed
if not exist "%TOOL%" goto failed
:choose
set "RUN=%~dp0..\out\r08-test-output\public-batch\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%\output" || goto failed
copy /y "%BUILD%\%APP%" "%RUN%\%APP%" >nul || goto failed
copy /y "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
type nul > "%RUN%\output\public-batch-test.permission" || goto failed
if /i "%~1"=="--existing-publish" (
    mkdir "%RUN%\output\existing" || goto failed
    echo R08 existing file - keep> "%RUN%\output\existing\r08-keep.txt" || goto failed
    echo Existing output: "%RUN%\output\existing"
)
if /i "%~1"=="--optional-publish" (
    mkdir "%RUN%\output\legacy" || goto failed
    echo Legacy output: "%RUN%\output\legacy"
    echo Trial output parent: "%RUN%\output"
)
set "PATH=%QT%;%PATH%"
if /i "%~1"=="--home-trial" (echo Trial output parent: "%RUN%\output") else if /i "%~1"=="--home-publish" (echo Trial output parent: "%RUN%\output") else echo Test output: "%RUN%\output"
start "" /wait "%RUN%\%APP%" %MODE%
if errorlevel 1 goto failed
exit /b 0
:failed
echo Public playlist batch test failed to start. Check the Debug build, Qt and C:\yt-dlp\yt-dlp.exe. 1>&2
exit /b 1
