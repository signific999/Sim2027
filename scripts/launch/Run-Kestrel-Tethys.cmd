@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry tethysice --vehicle Kestrel --date 2026-12-29 --time 03:06 --zone UTC %*
