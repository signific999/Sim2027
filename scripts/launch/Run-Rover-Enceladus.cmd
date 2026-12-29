@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry enceladusjets --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-29 --time 17:27 --zone UTC %*
