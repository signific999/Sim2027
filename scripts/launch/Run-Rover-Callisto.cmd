@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry basins --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-01-06 --time 04:36 --zone UTC %*
