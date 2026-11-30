@echo off
setlocal
if not "%~1"=="" exit /b 1
set "BUILD=%~dp0..\out\build\x64-debug"
set "QT=C:\Qt\6.8.3\msvc2022_64\bin"
set "APP=YtdlpGuiRelease_2.0.exe"
set "TOOL=C:\yt-dlp\yt-dlp.exe"
if not exist "%BUILD%\%APP%" goto failed
if not exist "%TOOL%" goto failed
if not exist "%QT%\Qt6Widgetsd.dll" goto failed
:choose
set "RUN=%~dp0..\out\r08-test-output\normal-home-desktop\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%" || goto failed
mkdir "%RUN%\r08-debug-profile" || goto failed
mkdir "%RUN%\ordinary-output" || goto failed
copy "%BUILD%\%APP%" "%RUN%\%APP%" >nul || goto failed
copy "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
set "PATH=%QT%;%PATH%"
echo Ordinary output: "%RUN%\ordinary-output"
echo Candidate output: "%~dp0..\out\r08-test-output\normal-home-candidates"
rem Actual no-argument startup; no trial flag and no network on launch.
start "" /wait "%RUN%\%APP%"
if errorlevel 1 goto failed
exit /b 0
:failed
echo R08 no-argument Debug copy could not start. Check x64-debug, local yt-dlp and Qt. 1>&2
exit /b 1
