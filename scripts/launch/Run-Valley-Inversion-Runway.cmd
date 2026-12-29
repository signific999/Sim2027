@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry runway --atmosphere inversion --clouds 0 --date 2026-12-29 --time 18:00 --zone UTC %*
