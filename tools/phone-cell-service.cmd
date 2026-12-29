@echo off
title Automatic test of the Phone Service. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts: nobody has started the service here"
%R% -t 10 -run "sc.exe query PhoneSvc"
%R% -t 10 -run "tasklist.exe"
%R% -t 60 -run "phonectl.exe wait 50"
%R% -t 10 -run "phonectl.exe status"
%R% -t 70 -run "phonectl.exe send self \"LiberNT sends this to itself\""
ping -n 8 127.0.0.1 > nul
%R% -t 10 -run "phonectl.exe read"
%R% -t 10 -run "reg.exe query HKCU\Software\LiberNT\Notifications /s"
%R% -say "=== call with tones"
start /b phonectl.exe call self 14
ping -n 9 127.0.0.1 > nul
%R% -t 10 -run "phonectl.exe tones 1 12#"
ping -n 8 127.0.0.1 > nul
%R% -say "=== service is started again"
%R% -t 15 -run "sc.exe stop PhoneSvc"
ping -n 4 127.0.0.1 > nul
%R% -t 15 -run "sc.exe start PhoneSvc"
ping -n 4 127.0.0.1 > nul
%R% -t 10 -run "phonectl.exe status"
%R% -t 10 -run "cmd.exe /c type %LOCALAPPDATA%\Phone\history.txt"
%R% -say "=== script ends"
%R% -restart yes
