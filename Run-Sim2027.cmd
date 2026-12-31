@echo off
cd /d "%~dp0"
if exist "Sim2027-Content.exe" start "" "Sim2027-Content.exe" --notify
build\Release\Sim2027.exe %*
if errorlevel 1 pause
