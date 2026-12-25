@echo off
call "%~dp0scripts\build_windows.bat" %*
exit /b %errorlevel%
