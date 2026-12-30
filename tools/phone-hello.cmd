@echo off
title Fingerprint service test, no fingers needed. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 20 -run "sc.exe query WbioSrvc"
%R% -t 60 -run "winbio_apitest.exe Session"
%R% -t 60 -run "hellocheck.exe list cancel"
%R% -t 20 -run "sc.exe query WbioSrvc"
%R% -t 30 -run "consent_winetest.exe verifier"
%R% -t 30 -run "cryptowinrt_winetest.exe crypto"
%R% -say "=== script ends"
%R% -restart yes
