@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry jezmesa --vehicle Kestrel --date 2026-12-23 --time 23:00 --zone UTC %*
