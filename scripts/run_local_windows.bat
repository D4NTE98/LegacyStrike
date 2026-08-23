@echo off
cd /d "%~dp0\.."
start "LegacyStrike Server" build\Release\legacystrike_server.exe --port 27015 --maxplayers 16
ping 127.0.0.1 -n 2 > nul
start "LegacyStrike Client" build\Release\legacystrike_client.exe
