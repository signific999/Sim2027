@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry prokofiev --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-06-15 --time 12:00 --zone UTC %*
