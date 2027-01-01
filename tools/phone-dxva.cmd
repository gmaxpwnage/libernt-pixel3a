@echo off
title Automatic video decoder test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
set F=ffmpeg.exe -v error -apply_cropping 0 -hwaccel d3d11va -hwaccel_output_format d3d11 -hwaccel_flags allow_profile_mismatch
set G=-vf hwdownload,format=nv12 -fps_mode passthrough -f md5 -
%R% -say "=== script starts"
%R% -t 10 -run "venuscheck.exe query"
%R% -t 20 -run "venuscheck.exe 2 1280 720 8 h264-b.vb"
%R% -t 60 -lines 60 -only video_decode d3d11_apitest.exe
%R% -t 30 -run "ffmpeg.exe -v verbose -hwaccel d3d11va -hwaccel_output_format d3d11 -i h264-b.mp4 %G%"
for %%f in (*.mp4 *.webm *.ivf) do %R% -say "FILE %%f" & %R% -t 30 -run "%F% -benchmark -v info -i %%f %G%"
for %%f in (*.264) do %R% -say "FILE %%f" & %R% -t 20 -run "%F% -i %%f %G%"
for %%f in (*.265) do %R% -say "FILE %%f" & %R% -t 20 -run "%F% -i %%f %G%"
%R% -t 10 -run "venuscheck.exe query"
%R% -say "=== script ends"
%R% -restart yes
