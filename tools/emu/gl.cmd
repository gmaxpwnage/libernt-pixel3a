@echo off
for %%d in (C D E F G H I) do if exist %%d:\logdisk.txt set L=%%d:
cd /d X:\Users\Public\Desktop
set NOPAUSE=1
runtests.exe -o %L% -t 60 -run "vorder.exe"
copy /y %L%\run.txt %L%\vorder.txt > nul
runtests.exe -o %L% -t 90 -run "glcheck.exe"
copy /y %L%\run.txt %L%\glcheck.txt > nul
runtests.exe -o %L% -t 40 -only wgl_ opengl32_apitest.exe
echo done > %L%\done.txt
