@echo off
title Storage power loss test. This phone restarts by itself
cd /d %SystemDrive%\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts on %SystemDrive%"
%R% -t 10 -run "cmd.exe /c vol %SystemDrive% & dir %SystemDrive%\ & type %SystemDrive%\starts.txt"
%R% -t 10 -run "cmd.exe /c echo start %DATE% %TIME%>>%SystemDrive%\starts.txt"
%R% -t 10 -run "cmd.exe /c copy /y %SystemRoot%\system32\ntoskrnl.exe %SystemDrive%\copy.bin & fc /b %SystemRoot%\system32\ntoskrnl.exe %SystemDrive%\copy.bin & dir %SystemDrive%\"
%R% -say "=== script ends"
for /l %%i in (1,1,40) do reg add HKLM\SYSTEM\Setup\PowerLoss /v Value%%i /t REG_SZ /d "%TIME% %RANDOM% some text that takes a cell of its own" /f >nul
rem A power loss on purpose: the registry has to recover from its log at the next start
%R% -restart yes
