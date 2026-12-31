/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Turns the screen. usage: rotcheck modes | set 0-3 | auto 0-3 | lock 0|1 | state | prefer 0-15 seconds
 *              auto does what the sensor service does, from a service of its own
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <winsvc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAME "rotcheck"
#define REPORT "\\rotcheck.txt" /* on the system drive */

static SERVICE_STATUS_HANDLE Handle;
static ULONG Wanted;

static BOOL Call(const char *Name, DWORD_PTR Argument)
{
    BOOL (WINAPI *Function)(DWORD_PTR) = (void *)GetProcAddress(LoadLibraryA("win32u.dll"), Name);

    return Function ? Function(Argument) : (SetLastError(ERROR_PROC_NOT_FOUND), FALSE);
}

static VOID Size(char *Text)
{
    DEVMODEA Mode = { .dmSize = sizeof(Mode) };
    AR_STATE State = -1;

    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &Mode);
    GetAutoRotationState(&State);
    sprintf(Text, "%lux%lu direction %lu, metrics %dx%d, auto rotation state %x\n", Mode.dmPelsWidth, Mode.dmPelsHeight, Mode.dmDisplayOrientation,
            GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), State);
}

static DWORD WINAPI Handler(DWORD Control, DWORD Type, void *Data, void *Context) { return ERROR_SUCCESS; }

static void WINAPI ServiceMain(DWORD Count, char **Arguments)
{
    SERVICE_STATUS Status = { SERVICE_WIN32_OWN_PROCESS, SERVICE_RUNNING };
    char Path[MAX_PATH];
    FILE *File = fopen(strcat(strcpy(Path, getenv("SystemDrive")), REPORT), "a");
    char Text[200];
    ULONG Start = GetTickCount();
    BOOL Present, Turned;

    Handle = RegisterServiceCtrlHandlerExA(NAME, Handler, NULL);
    SetServiceStatus(Handle, &Status);
    Present = Call("NtUserSetSensorPresence", TRUE);
    Turned = Call("NtUserAutoRotateScreen", Wanted);
    fprintf(File, "to %lu: present %d, turned %d, error %lu; ", Wanted, Present, Turned, GetLastError());
    Sleep(3000);
    fprintf(File, "%lu ms; ", GetTickCount() - Start);
    Size(Text);
    fprintf(File, "%s", Text);
    fclose(File);
    Status.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(Handle, &Status);
}

static int Auto(const char *Direction)
{
    char Path[MAX_PATH + 32];
    SC_HANDLE Manager = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS), Service;
    SERVICE_STATUS Status;

    GetModuleFileNameA(NULL, Path, MAX_PATH);
    strcat(Path, " service ");
    strcat(Path, Direction);
    Service = CreateServiceA(Manager, NAME, NAME, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, Path,
                             NULL, NULL, NULL, NULL, NULL);
    if (!Service || !StartServiceA(Service, 0, NULL))
        printf("service: %lu\n", GetLastError());
    do Sleep(200); while (QueryServiceStatus(Service, &Status) && Status.dwCurrentState != SERVICE_STOPPED);
    DeleteService(Service);
    CloseServiceHandle(Service);
    return 0;
}

int main(int Count, char **Arguments)
{
    DEVMODEA Mode = { .dmSize = sizeof(Mode) };
    ULONG Index, Last, Value = Count > 2 ? atoi(Arguments[2]) : 0;
    char Text[200];

    if (Count < 2)
        return 1;
    if (!strcmp(Arguments[1], "service"))
    {
        SERVICE_TABLE_ENTRYA Table[] = { { NAME, ServiceMain }, { NULL } };

        Wanted = Value;
        return !StartServiceCtrlDispatcherA(Table);
    }
    if (!strcmp(Arguments[1], "auto"))
        return Auto(Count > 2 ? Arguments[2] : "0");
    if (!strcmp(Arguments[1], "modes"))
    {
        for (Index = 0; EnumDisplaySettingsExA(NULL, Index, &Mode, EDS_ROTATEDMODE) && Index < 24; ++Index)
            printf("%lux%lux%lu direction %lu\n", Mode.dmPelsWidth, Mode.dmPelsHeight, Mode.dmBitsPerPel, Mode.dmDisplayOrientation);
    }
    if (!strcmp(Arguments[1], "set"))
    {
        EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &Mode);
        if ((Mode.dmDisplayOrientation ^ Value) & 1)
        {
            Last = Mode.dmPelsWidth;
            Mode.dmPelsWidth = Mode.dmPelsHeight;
            Mode.dmPelsHeight = Last;
        }
        Mode.dmDisplayOrientation = Value;
        Mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYORIENTATION;
        Last = GetTickCount();
        printf("result %ld", ChangeDisplaySettingsExA(NULL, &Mode, NULL, 0, NULL));
        printf(" after %lu ms\n", GetTickCount() - Last);
    }
    if (!strcmp(Arguments[1], "lock"))
        printf("lock %d, error %lu\n", Call("NtUserSetAutoRotation", !Value), GetLastError());
    if (!strcmp(Arguments[1], "prefer"))
    {
        ORIENTATION_PREFERENCE Preference = -1;
        HWND Window = CreateWindowExA(0, "STATIC", "prefer", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 300, 200, NULL, NULL, NULL, NULL);

        SetForegroundWindow(Window);
        printf("set %d", SetDisplayAutoRotationPreferences(Value));
        printf(", read %d: %d\n", GetDisplayAutoRotationPreferences(&Preference), Preference);
        for (Index = 0; Index < (Count > 3 ? atoi(Arguments[3]) : 4) * 20; ++Index)
        {
            MSG Message;

            while (PeekMessageA(&Message, NULL, 0, 0, PM_REMOVE))
                DispatchMessageA(&Message);
            Sleep(50);
        }
    }
    Size(Text);
    printf("%s", Text);
    return 0;
}
