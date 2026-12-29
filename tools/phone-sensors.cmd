@echo off
title Automatic sensor test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "cmd /c sc query SensorService"
%R% -t 10 -run "cmd /c reg query HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AutoRotation /s"
%R% -t 40 -run "sensorcheck.exe 1 50"
%R% -t 10 -run "cmd /c reg query HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AutoRotation /s"
%R% -t 10 -run "rotcheck.exe state"
%R% -t 30 -run "cmd /c showbench.exe 0 < nul"
%R% -t 10 -run "rotcheck.exe set 1"
%R% -t 30 -run "cmd /c showbench.exe 0 < nul"
%R% -screen 1080x2220/3
%R% -t 10 -run "rotcheck.exe set 2"
%R% -screen 1080x2220/3
%R% -t 10 -run "rotcheck.exe set 3"
%R% -t 10 -run "rotcheck.exe set 0"
%R% -t 10 -run "rotcheck.exe auto 1"
%R% -t 10 -run "rotcheck.exe state"
%R% -screen 1080x2220/3
%R% -say "=== script ends"
%R% -restart yes
