@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry prokofiev --vehicle Kestrel --date 2027-06-15 --time 12:00 --zone UTC %*
