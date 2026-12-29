@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry huygens --vehicle Kestrel --date 2027-01-12 --time 18:44 --zone UTC %*
