@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry jezdrive --vehicle ArmoredCar/ArmoredCarEV.veh --date 2026-12-23 --time 23:00 --zone UTC
