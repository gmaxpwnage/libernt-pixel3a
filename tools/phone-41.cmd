@echo off
title Automatic GPU test. This phone restarts by itself when it is done
cd /d X:\Users\Public\Desktop
set T=%TEMP%
mkdir %T%\c
set NOPAUSE=1
set R=runtests.exe -o %T%
set C=runtests.exe -o %T%\c
%R% -say "=== script starts"
%R% -t 60 -lines 40 -run "gpusleep.exe 30"
%R% -say "=== window tests without the restart of dwm"
%R% -t 40 -lines 20 -only frameless_present dxgi_apitest.exe
for %%i in (destroy_frames glass_adaptive glass_edge gpu_transition progressive_blur resize_frames screen_reads wallpaper_dim window_shadow) do %R% -t 40 -lines 20 -only %%i dwmstack_apitest.exe
%R% -say "=== dwm is restarted"
%R% -t 60 -lines 30 -only dwm_restart dwmstack_apitest.exe
%R% -t 60 -lines 30 -only glass_edge dwmstack_apitest.exe
%R% -screen 1080x2220/15
%C% -t 60 -lines 30 -only dwm_restart dwmstack_apitest.exe
%R% -say "=== a slow heap"
%R% -t 200 -lines 30 -only variant_heap d3d11_apitest.exe
%R% -t 60 -lines 30 -only video_convert d3d11_apitest.exe
%R% -t 60 -lines 30 -only warp_fl11 d3d11_apitest.exe
%R% -say "=== script ends"
%R% -restart yes
