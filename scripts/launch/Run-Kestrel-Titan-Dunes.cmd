@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry titandunes --vehicle Kestrel --date 2027-01-04 --time 11:25 --zone UTC %*
