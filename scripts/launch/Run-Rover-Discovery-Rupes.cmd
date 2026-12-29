@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry discoveryrupes --vehicle ArmoredCar/ArmoredCarEV.veh --date 2027-01-20 --time 12:00 --zone UTC %*
