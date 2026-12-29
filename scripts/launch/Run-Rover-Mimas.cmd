@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry mimasice --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-28 --time 19:32 --zone UTC %*
