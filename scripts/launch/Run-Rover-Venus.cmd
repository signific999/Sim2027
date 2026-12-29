@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry venera13 --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-04-29 --time 12:00 --zone UTC %*
