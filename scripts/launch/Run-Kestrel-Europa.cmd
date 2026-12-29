@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry europaice --vehicle Kestrel --date 2026-12-31 --time 21:40 --zone UTC %*
