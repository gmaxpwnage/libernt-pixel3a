@echo off
for %%d in (C D E F G H I) do if exist %%d:\logdisk.txt set L=%%d:
cd /d X:\Users\Public\Desktop
echo started > %L%\started.txt
start "dwm" /min runtests.exe -o %L% -t 900 -watch dwm.exe
taskkill /f /im werfault.exe
taskkill /f /im dwm.exe
ping -n 9 127.0.0.1 > nul
start "part1" runtests.exe -o %L% -t 30 -part 1/3 d3d11_apitest.exe dxgi_apitest.exe
start "part2" runtests.exe -o %L% -t 30 -part 2/3 d3d11_apitest.exe dxgi_apitest.exe
runtests.exe -o %L% -t 30 -part 3/3 d3d11_apitest.exe dxgi_apitest.exe
