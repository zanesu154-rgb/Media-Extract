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
set "RUN=%~dp0..\out\g4-history-trial\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%" || goto failed
mkdir "%RUN%\r08-debug-profile\g4-history-trial" || goto failed
mkdir "%RUN%\ordinary-output" || goto failed
copy "%BUILD%\%APP%" "%RUN%\%APP%" >nul || goto failed
copy "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
set "PATH=%QT%;%PATH%"
echo Ordinary output: "%RUN%\ordinary-output"
echo First launch. Close it to reopen the same isolated profile once.
start "" /wait "%RUN%\%APP%"
if errorlevel 1 goto failed
echo Second launch. No download is required.
start "" /wait "%RUN%\%APP%"
exit /b %errorlevel%
:failed
echo G4 isolated Debug history trial could not start. 1>&2
exit /b 1
