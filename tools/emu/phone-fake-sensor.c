/* A proximity sensor that only pretends, for the Phone Service in the emulator. The sensor is covered while \phonetest\near exists, and
   sensor.txt there tells when it is switched. Like the real one it tells its state when it is switched on, and then only changes. */
#include <windows.h>
#include <stdio.h>
#include "sensor.h"
static LONG Told;
static void Note(const char *T) { char B[80]; DWORD N; HANDLE F = CreateFileW(L"\\phonetest\\sensor.txt", FILE_APPEND_DATA, 7, NULL, OPEN_ALWAYS, 0, NULL); sprintf(B, "%lu sensor %s\r\n", GetTickCount(), T); WriteFile(F, B, (DWORD)strlen(B), &N, NULL); CloseHandle(F); }
DWORD SensorOpen(PSENSOR S, USAGE U, ULONG I, HANDLE A, HANDLE B) { Told = -1; Note(U == 0x12 && !A && !B ? "on" : "wrong"); return 0; }
VOID SensorClose(PSENSOR S) { Note("off"); }
BOOL SensorHas(PSENSOR S, USAGE F) { return F == 0x4b3; }
LONG SensorExponent(PSENSOR S, USAGE F) { return 0; }
DWORD SensorRead(PSENSOR S, HANDLE Cancel, DWORD Ms, ULONG Count, const USAGE *Fields, PLONG Values)
{
    DWORD Start = GetTickCount(), Wait = 0; LONG Near;
    for (;;)
    {
        Near = GetFileAttributesW(L"\\phonetest\\near") != INVALID_FILE_ATTRIBUTES;
        if (Near != Told) { Told = Near; *Values = !Near; return 0; }
        if (GetTickCount() - Start >= Ms) return WAIT_TIMEOUT;
        if (WaitForSingleObject(Cancel, 20) == WAIT_OBJECT_0) return ERROR_CANCELLED;
    }
}
