/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Brightness of the built-in display. usage: brightcheck state | set percent | auto 0|1 | watch seconds
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <winioctl.h>
#include <ntddvdeo.h>
#include <powrprof.h>
#include <stdio.h>
#include <stdlib.h>

static const GUID Video = { 0x7516b95f, 0xf776, 0x4464, { 0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99 } };
static const GUID Adaptive = { 0xfbd9aa66, 0x9553, 0x4097, { 0xba, 0x44, 0xed, 0x6e, 0x9d, 0x65, 0xea, 0xb8 } };

static HANDLE Open(void)
{
    HANDLE Lcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

    if (Lcd == INVALID_HANDLE_VALUE) printf("no LCD: %lu\n", GetLastError());
    return Lcd;
}

static int Get(HANDLE Lcd)
{
    DISPLAY_BRIGHTNESS b;
    DWORD n;

    if (!DeviceIoControl(Lcd, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, NULL, 0, &b, sizeof(b), &n, NULL)) { printf("query failed: %lu\n", GetLastError()); return -1; }
    return b.ucDCBrightness;
}

static void State(void)
{
    HANDLE Lcd = Open(), Event = OpenEventW(SYNCHRONIZE, FALSE, L"Global\\LiberNTAdaptiveBrightness");
    BYTE Levels[256];
    DWORD n = 0, Ac = 99, Dc = 99;
    GUID *Scheme;

    if (Lcd != INVALID_HANDLE_VALUE)
    {
        if (!DeviceIoControl(Lcd, IOCTL_VIDEO_QUERY_SUPPORTED_BRIGHTNESS, NULL, 0, Levels, sizeof(Levels), &n, NULL)) printf("levels failed: %lu\n", GetLastError());
        printf("brightness %d %%, %lu levels\n", Get(Lcd), n); CloseHandle(Lcd);
    }
    if (PowerGetActiveScheme(NULL, &Scheme) == ERROR_SUCCESS)
    {
        PowerReadACValueIndex(NULL, Scheme, &Video, &Adaptive, &Ac); PowerReadDCValueIndex(NULL, Scheme, &Video, &Adaptive, &Dc); LocalFree(Scheme);
    }
    printf("light sensor %s, moving %d, setting AC %lu DC %lu\n", Event ? "found" : "missing", Event && WaitForSingleObject(Event, 0) == WAIT_OBJECT_0, Ac, Dc);
}

int main(int argc, char **argv)
{
    HANDLE Lcd;
    int Value = argc > 2 ? atoi(argv[2]) : 0, Last = -2, Now;
    DWORD Start = GetTickCount(), n;

    if (argc > 2 && !strcmp(argv[1], "auto"))
    {
        GUID *Scheme;
        if (PowerGetActiveScheme(NULL, &Scheme)) return 1;
        printf("write %lu %lu, ", PowerWriteACValueIndex(NULL, Scheme, &Video, &Adaptive, Value), PowerWriteDCValueIndex(NULL, Scheme, &Video, &Adaptive, Value));
        printf("apply %lu\n", PowerSetActiveScheme(NULL, Scheme)); LocalFree(Scheme);
    }
    else if (argc > 2 && !strcmp(argv[1], "set"))
    {
        DISPLAY_BRIGHTNESS b = { DISPLAYPOLICY_BOTH, (UCHAR)Value, (UCHAR)Value };
        if ((Lcd = Open()) == INVALID_HANDLE_VALUE) return 1;
        Start = GetTickCount();
        if (!DeviceIoControl(Lcd, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &b, sizeof(b), NULL, 0, &n, NULL)) printf("set failed: %lu\n", GetLastError());
        printf("set %d in %lu ms, now %d\n", Value, GetTickCount() - Start, Get(Lcd));
    }
    else if (argc > 2 && !strcmp(argv[1], "watch"))
    {
        if ((Lcd = Open()) == INVALID_HANDLE_VALUE) return 1;
        for (; GetTickCount() - Start < (DWORD)Value * 1000; Sleep(10))
            if ((Now = Get(Lcd)) != Last) { printf("%lu:%d ", GetTickCount() - Start, Now); Last = Now; }
        printf("\n");
    }
    State();
    return 0;
}
