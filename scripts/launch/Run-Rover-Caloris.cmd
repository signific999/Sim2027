@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry caloris --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-04-04 --time 12:00 --zone UTC %*
