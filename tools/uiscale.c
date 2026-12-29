/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Sets the scale of the main display the way Settings does. usage: uiscale percent
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <libernt/monitordpi.h>

int main(int Count, char **Arguments)
{
    typedef DWORD_PTR (WINAPI *CALL_TWO)(DWORD_PTR, DWORD_PTR, DWORD);
    CALL_TWO CallTwo = (CALL_TWO)(void *)GetProcAddress(LoadLibraryW(L"win32u.dll"), "NtUserCallTwoParam");
    HMONITOR Monitor = MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);

    if (Count < 2 || !CallTwo || !CallTwo((DWORD_PTR)Monitor, MulDiv(96, atoi(Arguments[1]), 100), ROS_SET_MONITOR_DPI))
        return printf("not set: %lu\n", GetLastError()), 1;
    return 0;
}
