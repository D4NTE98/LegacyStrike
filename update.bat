@echo off
setlocal
cd /d "%~dp0"
set "BRANCH=development/tactical-foundation"

git rev-parse --is-inside-work-tree >nul 2>&1
if errorlevel 1 goto failed

git fetch origin
if errorlevel 1 goto failed

git switch "%BRANCH%"
if errorlevel 1 goto failed

git pull --ff-only origin "%BRANCH%"
if errorlevel 1 goto failed

git log -1 --oneline
call "%~dp0build.bat"
if errorlevel 1 goto failed

echo.
echo Update and build completed.
echo Client: build\Release\legacystrike_client.exe
pause
exit /b 0

:failed
echo.
echo Update or build failed. Check the errors above.
echo Local changes have not been forcibly reset.
pause
exit /b 1
