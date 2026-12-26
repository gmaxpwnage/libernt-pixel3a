@echo off
for %%d in (C D E F G H I) do if exist %%d:\logdisk.txt set L=%%d:
cd /d X:\Users\Public\Desktop
set NOPAUSE=1
mkdir %L%\a
mkdir %L%\b
start "core" /min runtests.exe -o %L%\a -t 900 d3d10core_winetest.exe
start "dxgi" /min runtests.exe -o %L%\b -t 900 dxgi_winetest.exe
runtests.exe -o %L% -t 1500 d3d11_winetest.exe
:wait
ping -n 3 127.0.0.1 > nul
tasklist | find /i "winetest" > nul && goto wait
type %L%\a\summary.txt >> %L%\summary.txt
type %L%\b\summary.txt >> %L%\summary.txt
echo done > %L%\done.txt
