@echo off
title Automatic storage test. This phone restarts by itself when it is done
cd /d %SystemDrive%\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts on %SystemDrive%"
%R% -t 10 -run "cmd.exe /c vol %SystemDrive% & dir %SystemDrive%\ & type %SystemDrive%\starts.txt"
%R% -t 10 -run "cmd.exe /c echo start %DATE% %TIME%>>%SystemDrive%\starts.txt"
%R% -t 60 -run "emmccheck.exe"
%R% -t 10 -run "cmd.exe /c copy /y %SystemRoot%\system32\ntoskrnl.exe %SystemDrive%\copy.bin & fc /b %SystemRoot%\system32\ntoskrnl.exe %SystemDrive%\copy.bin & dir %SystemDrive%\"
%R% -say "=== script ends"
rem A normal shutdown: runtests -restart resets the phone at once and loses what is not on the storage yet
%SystemRoot%\system32\shutdown.exe /r /t 0
