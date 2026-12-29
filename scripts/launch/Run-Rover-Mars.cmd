@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --entry jezero --vehicle ArmoredCar/ArmoredCarEV.veh
