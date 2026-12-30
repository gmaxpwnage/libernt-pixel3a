@echo off
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 130 -run "proxlive.exe 110"
%R% -say "=== script ends"
%R% -restart yes
