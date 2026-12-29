@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry dioneice --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-29 --time 12:37 --zone UTC %*
