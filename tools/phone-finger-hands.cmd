@echo off
title Fingerprint test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 90 -run "fingercheck.exe info"
cls
echo STEP 1 of 4: RIGHT INDEX finger
echo Touch the sensor on the back, lift, touch again. About 8 to 15 times, until this text changes.
%R% -t 300 -run "fingercheck.exe enroll"
cls
echo STEP 2 of 4: RIGHT INDEX finger again, 3 touches
%R% -t 200 -run "fingercheck.exe match 3"
cls
echo STEP 3 of 4: now the WRONG finger: LEFT INDEX, 5 touches
%R% -say "=== wrong finger"
%R% -t 320 -run "fingercheck.exe match 5"
cls
echo STEP 4 of 4: RIGHT INDEX finger, 3 touches
%R% -say "=== right finger"
%R% -t 140 -run "fingercheck.exe match 3"
cls
echo Done. The test finger is being deleted.
%R% -t 60 -run "fingercheck.exe delete"
%R% -say "=== script ends"
%R% -restart yes
