/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shows live, in the whole screen, what the proximity sensor says. usage: proxlive [longest seconds]
 *              On the phone, from RAM: CMD=tools/phone-prox.cmd MORE=proxlive tools/phone-sensors.sh NAME. Someone has to cover the sensor by hand.
 *              Ends 6 s after the fourth change. Without a change for 6 s it switches the sensor off and on, which makes it tell its state again.
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <stdio.h>
#include <stdlib.h>

#define PAGE 0x20

static LONG State = -1;
static ULONG Changes, Start, Seconds = 100;
static HANDLE File = INVALID_HANDLE_VALUE;
static PHIDP_PREPARSED_DATA Data;
static HIDP_CAPS Caps;

static LRESULT CALLBACK Proc(HWND Window, UINT Message, WPARAM W, LPARAM L)
{
    PAINTSTRUCT Paint;
    RECT Rect;
    WCHAR Text[300];
    HFONT Font;
    HBRUSH Brush;
    HDC Dc;

    if (Message != WM_PAINT)
        return DefWindowProcW(Window, Message, W, L);
    Dc = BeginPaint(Window, &Paint);
    GetClientRect(Window, &Rect);
    Brush = CreateSolidBrush(State == 1 ? RGB(0, 130, 0) : RGB(150, 0, 0));
    FillRect(Dc, &Rect, Brush);
    DeleteObject(Brush);
    Font = CreateFontW(-Rect.right / 14, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Tahoma");
    SelectObject(Dc, Font);
    SetTextColor(Dc, RGB(255, 255, 255));
    SetBkMode(Dc, TRANSPARENT);
    wsprintfW(Text, L"\n\n\n\n\nSensor says: %s\n\nCover the TOP EDGE of the screen, next to the earpiece, with your hand.\n\n"
              L"Red = far, green = near.\n\nCover 3 s, uncover 3 s, twice.\n\nChanges: %lu of 4", State == 1 ? L"NEAR" : State ? L"nothing yet" : L"FAR", Changes);
    Rect.left += 30; Rect.right -= 30;
    DrawTextW(Dc, Text, -1, &Rect, DT_WORDBREAK);
    DeleteObject(Font);
    EndPaint(Window, &Paint);
    return 0;
}

static void Select(char *Report, USAGE First, USAGE Last, USAGE Wanted)
{
    ULONG Count;
    USAGE Usage;

    for (Usage = First; Usage <= Last; ++Usage)
    {
        Count = 1;
        HidP_UnsetUsages(HidP_Feature, PAGE, 0, &Usage, &Count, Data, Report, Caps.FeatureReportByteLength);
    }
    Count = 1;
    HidP_SetUsages(HidP_Feature, PAGE, 0, &Wanted, &Count, Data, Report, Caps.FeatureReportByteLength);
}

static void Switch(BOOL On)
{
    HIDP_VALUE_CAPS Value[8];
    USHORT Many = 8;
    char Report[64] = { 0 };

    HidP_GetValueCaps(HidP_Input, Value, &Many, Data);
    Report[0] = Value[0].ReportID;
    HidD_GetFeature(File, Report, Caps.FeatureReportByteLength);
    HidP_SetUsageValue(HidP_Feature, PAGE, 0, 0x30e, 100, Data, Report, Caps.FeatureReportByteLength);
    Select(Report, 0x850, 0x855, On ? 0x851 : 0x855);
    Select(Report, 0x840, 0x845, On ? 0x841 : 0x840);
    if (!HidD_SetFeature(File, Report, Caps.FeatureReportByteLength))
        printf("not switched: %lu\n", GetLastError());
}

static BOOL Open(void)
{
    SP_DEVICE_INTERFACE_DATA Interface = { sizeof(Interface) };
    union { SP_DEVICE_INTERFACE_DETAIL_DATA_W Detail; char Space[1024]; } Path;
    HDEVINFO Set;
    ULONG Index;
    GUID Guid;

    HidD_GetHidGuid(&Guid);
    Set = SetupDiGetClassDevsW(&Guid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    for (Index = 0; SetupDiEnumDeviceInterfaces(Set, NULL, &Guid, Index, &Interface); ++Index)
    {
        Path.Detail.cbSize = sizeof(Path.Detail);
        if (!SetupDiGetDeviceInterfaceDetailW(Set, &Interface, &Path.Detail, sizeof(Path), NULL, NULL))
            continue;
        File = CreateFileW(Path.Detail.DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
        if (File == INVALID_HANDLE_VALUE)
            continue;
        if (HidD_GetPreparsedData(File, &Data))
        {
            HidP_GetCaps(Data, &Caps);
            if (Caps.UsagePage == PAGE && Caps.Usage == 0x12)
                return TRUE;
            HidD_FreePreparsedData(Data);
        }
        CloseHandle(File);
    }
    return FALSE;
}

int main(int Count, char **Arguments)
{
    WNDCLASSW Class = { 0, Proc, 0, 0, GetModuleHandleW(NULL), NULL, NULL, NULL, NULL, L"proxlive" };
    BOOL Asked = TRUE, Pending = FALSE;
    OVERLAPPED Over = { 0 };
    ULONG Quiet, Done = 0;
    char Report[64];
    HWND Window;
    DWORD Got;
    MSG Message;

    if (Count > 1)
        Seconds = atoi(Arguments[1]);
    if (!Open())
    {
        printf("no proximity sensor\n");
        return 1;
    }
    RegisterClassW(&Class);
    Window = CreateWindowExW(WS_EX_TOPMOST, Class.lpszClassName, L"", WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, Class.hInstance, NULL);
    Over.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    Start = Quiet = GetTickCount();
    Switch(TRUE);
    while (GetTickCount() - Start < Seconds * 1000 && !(Done && GetTickCount() - Done > 6000))
    {
        while (PeekMessageW(&Message, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&Message);
        if (!Pending)
        {
            ReadFile(File, Report, Caps.InputReportByteLength, NULL, &Over);
            Pending = TRUE;
        }
        if (WaitForSingleObject(Over.hEvent, 50) == WAIT_OBJECT_0)
        {
            LONG Value = 0; /* the field says out of range */

            Pending = FALSE;
            if (GetOverlappedResult(File, &Over, &Got, FALSE) &&
                HidP_GetUsageValue(HidP_Input, PAGE, 0, 0x4b3, (PULONG)&Value, Data, Report, Caps.InputReportByteLength) == HIDP_STATUS_SUCCESS)
            {
                Value = !Value;
                printf("%6lu ms: %s%s\n", GetTickCount() - Start, Value ? "NEAR" : "far", Asked ? " (told after switching on)" : " (told by itself)");
                fflush(NULL);
                if (State != -1 && Value != State && ++Changes == 4)
                    Done = GetTickCount();
                State = Value;
                Asked = FALSE;
                Quiet = GetTickCount();
                InvalidateRect(Window, NULL, FALSE);
            }
        }
        else if (GetTickCount() - Quiet > 6000)
        {
            Switch(FALSE);
            Switch(TRUE);
            Asked = TRUE;
            Quiet = GetTickCount();
        }
    }
    printf("%lu changes in %lu s\n", Changes, (GetTickCount() - Start) / 1000);
    CancelIo(File);
    Switch(FALSE);
    return 0;
}
