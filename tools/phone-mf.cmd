@echo off
title Automatic video decoder test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
set R=runtests.exe -o %T%
set F=ffmpeg.exe -v error -apply_cropping 0 -hwaccel d3d11va -hwaccel_output_format d3d11 -hwaccel_flags allow_profile_mismatch
%R% -say "=== script starts"
rem The test image is not set up like an installed system
for %%d in (winegstreamer mf mfmp4srcsnk mfsrcsnk mfreadwrite mfplay msvproc msmpeg2vdec) do regsvr32 /s %%d.dll
%R% -t 10 -run "venuscheck.exe query"
%R% -t 60 -lines 80 -only DecoderSurfaces mf_apitest.exe
%R% -t 60 -lines 60 -only SampleCopy mf_apitest.exe
%R% -t 90 -lines 80 -only mfplat mfreadwrite_winetest.exe
for %%f in (*.mp4) do %R% -t 30 -run "mfspeed.exe %%f"
for %%f in (*.mp4) do %R% -t 30 -run "mfspeed.exe %%f software"
%R% -t 60 -lines 60 -only video_decode d3d11_apitest.exe
%R% -say "=== script ends"
%R% -restart yes
