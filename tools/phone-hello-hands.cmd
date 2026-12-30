@echo off
title Fingerprint service test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
cls
echo STEP 1 of 4: RIGHT INDEX finger
echo Touch the sensor on the back, lift, touch again, until this text changes.
%R% -t 300 -run "hellocheck.exe enroll"
cls
echo STEP 2 of 4: RIGHT INDEX finger, 2 touches
%R% -t 120 -run "hellocheck.exe list identify verify"
cls
echo STEP 3 of 4: the WRONG finger: LEFT INDEX, 2 touches
%R% -say "=== wrong finger"
%R% -t 120 -run "hellocheck.exe identify verify"
cls
echo STEP 4 of 4: RIGHT INDEX finger, 1 touch
%R% -say "=== right finger"
%R% -t 60 -run "hellocheck.exe identify"
cls
echo Done. The test finger is being deleted.
%R% -t 60 -run "hellocheck.exe delete list"
%R% -say "=== script ends"
%R% -restart yes
