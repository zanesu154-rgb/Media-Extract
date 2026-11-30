@echo off
setlocal
set "BUILD=%~dp0..\out\build\x64-debug"
set "QT=C:\Qt\6.8.3\msvc2022_64\bin"
set "TOOL=C:\yt-dlp\yt-dlp.exe"
set "APP=public_playlist_preview.exe"
if not exist "%BUILD%\%APP%" goto failed
if not exist "%QT%\Qt6Widgetsd.dll" goto failed
if not exist "%TOOL%" goto failed
:choose
set "RUN=%~dp0..\out\r08-test-output\public-preview\%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%RUN%" goto choose
mkdir "%RUN%" || goto failed
copy /y "%BUILD%\%APP%" "%RUN%\%APP%" >nul || goto failed
copy /y "%TOOL%" "%RUN%\yt-dlp.exe" >nul || goto failed
set "PATH=%QT%;%PATH%"
if /i "%~1"=="--self-test" (
    set "QT_QPA_PLATFORM=offscreen"
    start "" /wait "%RUN%\%APP%" --self-test
) else if /i "%~1"=="--download-test" (
    start "" /wait "%RUN%\%APP%" --download-test
) else (
    if not "%~1"=="" goto failed
    start "" /wait "%RUN%\%APP%"
)
if errorlevel 1 goto failed
exit /b 0
:failed
echo Preview could not start. Check Debug build, Qt, and C:\yt-dlp\yt-dlp.exe. 1>&2
exit /b 1
