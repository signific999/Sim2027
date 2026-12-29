@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry mimasice --vehicle Kestrel --date 2026-12-28 --time 19:32 --zone UTC %*
