@echo off
title Automatic flash test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 10 -run "sc.exe query qcomflash"
%R% -t 10 -run "sc.exe query qcomcam"
%R% -t 20 -run "hal_apitest.exe FdtPnp"
%R% -t 25 -run "flashcheck.exe lamp"
%R% -t 40 -run "flashcheck.exe torch"
%R% -t 25 -run "flashcheck.exe lamp"
%R% -say "=== script ends"
%R% -restart yes
