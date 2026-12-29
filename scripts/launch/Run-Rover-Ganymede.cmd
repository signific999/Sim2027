@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry grooves --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-01-03 --time 07:31 --zone UTC %*
