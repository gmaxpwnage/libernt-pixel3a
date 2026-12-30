@echo off
title Automatic fingerprint test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "sc.exe query qcomfp"
%R% -t 90 -run "fingercheck.exe info"
%R% -t 90 -run "fingercheck.exe cancel 100"
%R% -t 20 -run "fingercheck.exe info"
%R% -say "=== script ends"
%R% -restart yes
