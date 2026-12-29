@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry discoveryrupes --vehicle Kestrel --date 2027-01-20 --time 12:00 --zone UTC %*
