@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --scenario Truman.xml %*
