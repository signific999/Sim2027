@echo off
cd /d "%~dp0"
build\Release\Sim2027.exe %*
if errorlevel 1 pause
