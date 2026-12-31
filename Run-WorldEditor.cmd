@echo off
cd /d "%~dp0"
if /i "%~1"=="--smoke" (
    "build\Release\WorldEditor.exe" --smoke
    if errorlevel 1 exit /b 1
    exit /b 0
)
start "" "build\Release\WorldEditor.exe" %*
