@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry coprille --vehicle Kestrel --date 2026-12-29 --time 15:00 --zone UTC %*
