@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry titanshore --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-01-09 --time 03:02 --zone UTC %*
