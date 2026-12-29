@echo off
cd /d "%~dp0"
if "%~1"=="" (
 start "" build\Release\FlightLab.exe
) else (
 build\Release\FlightLab.exe %*
)
