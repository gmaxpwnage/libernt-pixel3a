@echo off
title Automatic camera app test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 45 -run "focuscheck.exe"
start camera.exe /camera:1
%R% -t 45 -run "camclick.exe focus=0 off@0 focus=1150 off@0 focus off on@100"
%R% -screen 1080x2220/3
taskkill /im camera.exe
ping -n 3 127.0.0.1 > nul
start camera.exe /camera:0
%R% -t 30 -run "camclick.exe off auto on off on"
%R% -screen 1080x2220/3
%R% -say "=== script ends"
%R% -restart yes
