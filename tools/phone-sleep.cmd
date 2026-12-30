@echo off
title Automatic sleep test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "sleepcheck.exe state"
ping -n 25 127.0.0.1 > nul
%R% -t 60 -run "sleepcheck.exe watch 15 screen-on"
%R% -t 10 -run "sleepcheck.exe sleep"
ping -n 4 127.0.0.1 > nul
%R% -t 60 -run "sleepcheck.exe watch 40 asleep"
%R% -t 10 -run "sleepcheck.exe on"
%R% -t 60 -run "sleepcheck.exe watch 15 awake-again"
%R% -t 10 -run "sleepcheck.exe off"
ping -n 3 127.0.0.1 > nul
%R% -t 10 -run "sleepcheck.exe on"
ping -n 3 127.0.0.1 > nul
%R% -say "=== script ends"
%R% -restart yes
