@echo off
title Automatic cellular test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
%R% -say "=== script starts"
%R% -t 60 -run "phonectl.exe wait 50"
%R% -t 70 -run "phonectl.exe send self \"LiberNT sends this to itself\""
%R% -say "=== long text"
%R% -t 70 -run "phonectl.exe send self \"This text is longer than one message of 160 characters, so it has to go out in several parts that all carry the same number, or the receiver cannot put them together again. The end.\""
ping -n 4 127.0.0.1 > nul
%R% -t 10 -run "phonectl.exe read"
%R% -say "=== text and call together"
start /b phonectl.exe send self "during a call"
%R% -t 45 -run "phonectl.exe call self 12"
%R% -say "=== second call"
%R% -t 45 -run "phonectl.exe call self 12"
%R% -t 10 -run "phonectl.exe read"
%R% -t 15 -run "ping.exe -n 3 1.1.1.1"
%R% -t 10 -run "phonectl.exe status"
%R% -t 10 -run "cmd.exe /c dir \"%ProgramData%\Microsoft\Windows\Start Menu\Programs\""
%R% -say "=== script ends"
%R% -restart yes
