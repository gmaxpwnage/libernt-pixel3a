/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Touches the screen, with Notepad in front if it runs. usage: osktouch x,y ... (tap), x,y+x,y (the second finger comes before the first one goes), hold:x,y, layout:00000407 (of Notepad), contrast:on, contrast:off
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>

static POINTER_TOUCH_INFO Fingers[2];

static void Send(int Count, DWORD First, DWORD Second)
{
    Fingers[0].pointerInfo.pointerFlags = First;
    Fingers[1].pointerInfo.pointerFlags = Second;
    if (!InjectTouchInput(Count, Fingers))
        printf("not injected: %lu\n", GetLastError());
    Sleep(60);
}

int main(int Count, char **Arguments)
{
    const DWORD Down = POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT, Up = POINTER_FLAG_UP;
    const DWORD Stay = POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
    int Index, Finger, Hold;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetForegroundWindow(FindWindowW(L"Notepad", NULL));
    Sleep(300);
    if (!InitializeTouchInjection(2, TOUCH_FEEDBACK_NONE))
        return printf("no touch injection: %lu\n", GetLastError()), 1;
    for (Index = 1; Index < Count; ++Index)
    {
        POINT Points[2] = { { 0 } };
        char *Text = Arguments[Index];

        if (!strncmp(Text, "layout:", 7))
        {
            HKL Layout = LoadKeyboardLayoutA(Text + 7, 0);

            PostMessageW(FindWindowW(L"Notepad", NULL), WM_INPUTLANGCHANGEREQUEST, 0, (LPARAM)Layout);
            Sleep(1000);
            continue;
        }
        if (!strncmp(Text, "contrast:", 9))
        {
            HIGHCONTRASTW Contrast = { sizeof(Contrast) };

            SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0);
            Contrast.dwFlags = strcmp(Text + 9, "on") ? Contrast.dwFlags & ~HCF_HIGHCONTRASTON : Contrast.dwFlags | HCF_HIGHCONTRASTON;
            SystemParametersInfoW(SPI_SETHIGHCONTRAST, sizeof(Contrast), &Contrast, SPIF_SENDCHANGE);
            Sleep(1000);
            continue;
        }
        Hold = !strncmp(Text, "hold:", 5);
        Finger = sscanf(Text + 5 * Hold, "%ld,%ld+%ld,%ld", &Points[0].x, &Points[0].y, &Points[1].x, &Points[1].y) / 2;
        ZeroMemory(Fingers, sizeof(Fingers));
        Fingers[0].pointerInfo.pointerType = Fingers[1].pointerInfo.pointerType = PT_TOUCH;
        Fingers[1].pointerInfo.pointerId = 1;
        Fingers[0].pointerInfo.ptPixelLocation = Points[0];
        Fingers[1].pointerInfo.ptPixelLocation = Points[1];
        Send(1, Down, 0);
        for (; Hold && Hold < 20; ++Hold)
            Send(1, Stay, 0);
        if (Finger == 2)
        {
            Send(2, Stay, Down);
            Send(2, Up, Stay);
            Fingers[0] = Fingers[1];
        }
        Send(1, Up, 0);
    }
    return 0;
}
