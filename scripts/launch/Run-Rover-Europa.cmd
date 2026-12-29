@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry europaice --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-31 --time 21:40 --zone UTC %*
