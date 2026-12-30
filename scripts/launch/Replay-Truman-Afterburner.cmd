@echo off
cd /d "%~dp0..\.."
call Run-Sim2027.cmd --scenario TrumanRecovery.xml --playback "recordings\F14B-Truman-Wire3-AB.simrec" %*
