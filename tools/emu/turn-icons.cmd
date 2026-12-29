@echo off
if "%1"=="" (
start /min cmd /c "%~f0" go
exit
)
copy X:\Users\Public\Desktop\rotcheck.exe X:\r.exe
ping -n 6 127.0.0.1 >nul
X:\r.exe set 1
ping -n 3 127.0.0.1 >nul
for %%i in (1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23) do echo x> "X:\Users\Public\Desktop\Note number %%i.txt"
echo x> "X:\Users\Public\Desktop\Same name.txt"
echo x> "X:\Users\Public\Desktop\Same name.log"
echo x> "X:\Users\Public\Desktop\A very long name for one of the files that needs five or more lines below its icon.txt"
ping -n 12 127.0.0.1 >nul
for %%d in (0 1 2 3 0) do (
X:\r.exe set %%d
ping -n 6 127.0.0.1 >nul
)
