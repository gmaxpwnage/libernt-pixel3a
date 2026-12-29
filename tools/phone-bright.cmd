@echo off
title Automatic brightness test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "cmd /c sc query SensorService"
%R% -t 10 -run "brightcheck.exe watch 3"
%R% -say "=== slider change is kept"
%R% -t 10 -run "brightcheck.exe set 30"
%R% -t 10 -run "brightcheck.exe watch 3"
%R% -say "=== automatic off"
%R% -t 10 -run "brightcheck.exe auto 0"
%R% -t 10 -run "brightcheck.exe set 0"
%R% -t 10 -run "brightcheck.exe set 50"
%R% -t 10 -run "brightcheck.exe set 100"
%R% -t 10 -run "brightcheck.exe watch 2"
%R% -t 20 -run "sensorcheck.exe 2 250 41"
%R% -say "=== automatic on"
%R% -t 10 -run "brightcheck.exe auto 1"
%R% -t 10 -run "brightcheck.exe watch 4"
%R% -screen 1080x2220/3
%R% -t 60 powrprof_apitest.exe
%R% -t 60 -only LcdBrightness monitor_apitest.exe
%R% -t 60 -only SystemPage systemsettings_apitest.exe
%R% -t 60 -only ServicePowerSetting advapi32_apitest.exe
%R% -t 10 -run "brightcheck.exe state"
%R% -say "=== script ends"
%R% -restart yes
