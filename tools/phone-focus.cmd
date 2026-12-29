@echo off
title Automatic focus test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 55 -run "focuscheck.exe"
%R% -say "=== script ends"
%R% -restart yes
