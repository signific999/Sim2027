@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --vehicle Raceta --entry coprille --effects 2 %*
