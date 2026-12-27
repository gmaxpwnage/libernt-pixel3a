@echo off
title Automatic camera test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "sc.exe query qcomcam"
%R% -t 12 -run "camtest.exe 4 2 0"
%R% -t 12 -run "camtest.exe 4 2 1"
%R% -t 12 -run "camtest.exe both"
%R% -t 50 -run "camtest.exe cycle"
%R% -t 12 -run "camtest.exe 3 0 0"
%R% -t 12 -run "camtest.exe 3 0 1"
start camera.exe /camera:1
ping -n 9 127.0.0.1 > nul
%R% -screen 1080x2220/6
%R% -say "=== script ends"
%R% -restart yes
