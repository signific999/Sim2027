@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --scenario ValleyLights.xml --atmosphere standard --clouds 2 --date 2026-09-21 --time 14:40 --zone UTC %*
