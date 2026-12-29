@echo off
setlocal
title Kingdom Hearts II Final Mix for New 3DS
cd /d "%~dp0"
if not exist "%~dp0make_cia.sh" goto notunpacked
set DISTRO=Ubuntu-24.04

wsl.exe -d %DISTRO% -u root -- true >nul 2>&1
if not errorlevel 1 goto build

echo.
echo   The build needs Linux inside Windows (WSL, made by Microsoft).
echo   It is not on this PC yet. It will be installed now: %DISTRO%, about 1 GB.
echo   If Windows asks "Do you want to allow this app to make changes", click YES.
echo.
echo   Close this window if you do not want that. Otherwise:
pause
wsl.exe --install -d %DISTRO% --no-launch
echo.
wsl.exe -d %DISTRO% -u root -- true >nul 2>&1
if not errorlevel 1 goto build
echo   -----------------------------------------------------------------
echo   NOW RESTART YOUR PC, then double-click START_WINDOWS.bat again.
echo.
echo   You did that already and see this text again?
echo   Open "Ubuntu 24.04" once from the Windows start menu, choose any
echo   name and password there, close it, and double-click this file again.
echo   Still no luck: see "Problems" in the README.
echo   -----------------------------------------------------------------
echo.
pause
exit /b 1

:build
wsl.exe -d %DISTRO% -u root -- bash ./make_cia.sh
if errorlevel 1 goto failed
if exist "%~dp0output\cias\kh2game.cia" start "" explorer.exe "%~dp0output"
echo.
pause
exit /b 0

:failed
echo.
echo   It did not finish. Read the text above, then double-click START_WINDOWS.bat again.
echo   Finished steps are kept, it goes on where it stopped.
echo.
pause
exit /b 1

:notunpacked
echo.
echo   Please unpack the whole ZIP first (right click on it, "Extract all"),
echo   then double-click START_WINDOWS.bat in the unpacked folder.
echo.
pause
exit /b 1
