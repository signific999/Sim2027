@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry rheaice --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-31 --time 12:17 --zone UTC %*
