@echo off
title Automatic test of focus on a point. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 55 -run "pointcheck.exe"
start camera.exe /camera:1
%R% -t 45 -run "camclick.exe tap=30,30 tap=70,70 off@0 focus tap=50,50 focus=400"
start /min camclick.exe tap=40,40
ping -n 4 127.0.0.1 > nul
%R% -screen 1080x2220/3
%R% -say "=== script ends"
%R% -restart yes
