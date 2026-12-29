@echo off
cd /d "%~dp0..\.."
call scripts\launch\Run-Jezero.cmd --vr %*
