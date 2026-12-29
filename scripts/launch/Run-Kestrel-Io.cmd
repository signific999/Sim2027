@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry pele --vehicle Kestrel --date 2026-12-29 --time 14:32 --zone UTC %*
