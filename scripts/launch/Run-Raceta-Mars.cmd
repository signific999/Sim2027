@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --vehicle Raceta --entry jezmesa --effects 2 %*
