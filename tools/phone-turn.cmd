@echo off
rem A phone started from RAM often has too little contiguous memory for a turn while the compositor holds its surfaces
title Automatic screen turning test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
ping -n 5 127.0.0.1 > nul
%R% -say "=== script starts"
%R% -t 15 -run "cmd /c taskkill /f /im dwm.exe & rotcheck.exe set 1"
ping -n 6 127.0.0.1 > nul
%R% -screen 1080x2220/3
%R% -t 15 -run "cmd /c taskkill /f /im dwm.exe & rotcheck.exe set 2"
ping -n 6 127.0.0.1 > nul
%R% -screen 1080x2220/3
%R% -t 15 -run "cmd /c taskkill /f /im dwm.exe & rotcheck.exe set 3"
ping -n 6 127.0.0.1 > nul
%R% -screen 1080x2220/3
%R% -t 30 -run "cmd /c showbench.exe 0 < nul"
%R% -t 15 -run "cmd /c taskkill /f /im dwm.exe & rotcheck.exe set 0"
%R% -t 15 -run "cmd /c taskkill /f /im dwm.exe & rotcheck.exe auto 1"
%R% -t 10 -run "rotcheck.exe state"
%R% -say "=== script ends"
%R% -restart yes
