@echo off
for %%d in (C D E F G H I) do if exist %%d:\logdisk.txt set L=%%d:
cd /d X:\Users\Public\Desktop
set NOPAUSE=1
set VK_DRIVER_FILES=%SystemRoot%\System32\freedreno_icd.json
runtests.exe -o %L% -t 90 -run "vkcheck.exe -nowindow"
runtests.exe -o %L% -t 90 -run "vkcheck.exe"
runtests.exe -o %L% -t 40 vulkan-1_apitest.exe
echo done > %L%\done.txt
