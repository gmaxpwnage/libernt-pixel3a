/* The biometric service with a pretended sensor, for computers without one: takes the place of sensor.c. Built by finger-build-fake.sh.
 * Touches come from a small disk that the host writes to (tools/emu/finger-touch.sh): "FAKEFINGER <number of the touch> <finger>\n",
 * finger 0 is a touch that cannot be read. */
#include <initguid.h>
#include "wbiosrvc.h"
#include <stdio.h>
#include <stdlib.h>

#define TOUCHES 4

static ULONG Templates[FINGER_LIMIT], Count, Missing, Candidate, LastTouch, Touch, Finger;
static BOOLEAN Enrolling;
static UCHAR Wanted;
static volatile LONG StopPoll;
static HANDLE Poller;

static BOOLEAN ReadTouch(HANDLE Disk, PULONG Number, PULONG Which)
{
    static __declspec(align(4096)) CHAR Sector[4096];
    LARGE_INTEGER Start = { 0 };
    DWORD Bytes;

    if (!SetFilePointerEx(Disk, Start, NULL, FILE_BEGIN) || !ReadFile(Disk, Sector, 512, &Bytes, NULL) || Bytes != 512) return FALSE;
    Sector[511] = 0;
    if (memcmp(Sector, "FAKEFINGER ", 11)) return FALSE;
    *Number = strtoul(Sector + 11, NULL, 10);
    *Which = strtoul(strchr(Sector + 11, ' ') ? strchr(Sector + 11, ' ') : "0", NULL, 10);
    return TRUE;
}

static ULONG IndexOf(ULONG Template)
{
    ULONG i;

    for (i = 0; i < Count && Templates[i] != Template; i++);
    return i;
}

HRESULT SensorControl(HANDLE Device, DWORD Code, PVOID Input, DWORD InputSize, PVOID Output, DWORD OutputSize)
{
    ULONG i;

    if (Code == IOCTL_FINGER_BEGIN_ENROLL) { Enrolling = TRUE; Missing = TOUCHES; Candidate = 0; }
    else if (Code == IOCTL_FINGER_DISCARD_ENROLL) Enrolling = FALSE;
    else if (Code == IOCTL_FINGER_COMMIT_ENROLL)
    {
        if (!Enrolling || Missing || Count == FINGER_LIMIT) return WINBIO_E_DEVICE_FAILURE;
        Enrolling = FALSE; Templates[Count++] = Candidate; ((PFINGER_TEMPLATE)Output)->Template = Candidate;
    }
    else if (Code == IOCTL_FINGER_LIST)
    {
        PFINGER_TEMPLATES List = Output;
        ZeroMemory(List, sizeof(*List)); List->Count = Count; CopyMemory(List->Templates, Templates, sizeof(Templates));
    }
    else if (Code == IOCTL_FINGER_DELETE)
    {
        if ((i = IndexOf(((PFINGER_TEMPLATE)Input)->Template)) == Count) return WINBIO_E_DEVICE_FAILURE;
        Templates[i] = Templates[--Count];
    }
    DPRINT1("fake finger: control %lx, %lu kept\n", Code, Count);
    return S_OK;
}

HANDLE SensorOpen(WBIO_SENSOR *Sensor)
{
    WCHAR Path[32];
    HANDLE Disk;
    ULONG i;

    ZeroMemory(Sensor, sizeof(*Sensor));
    for (i = 0; i < 8; i++)
    {
        swprintf(Path, ARRAYSIZE(Path), L"\\\\.\\PhysicalDrive%lu", i);
        Disk = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
        if (Disk == INVALID_HANDLE_VALUE) continue;
        if (ReadTouch(Disk, &LastTouch, &Finger))
        {
            Sensor->SubType = WINBIO_FP_SENSOR_SUBTYPE_TOUCH; Sensor->Capabilities = WINBIO_CAPABILITY_SENSOR | WINBIO_CAPABILITY_MATCHING | WINBIO_CAPABILITY_DATABASE;
            wcscpy(Sensor->Manufacturer, L"LiberNT"); wcscpy(Sensor->Model, L"Pretended sensor"); wcscpy(Sensor->Description, L"Pretended sensor");
            wcscpy(Sensor->DeviceInstanceId, L"ROOT\\FAKEFINGER\\0000");
            return Disk;
        }
        CloseHandle(Disk);
    }
    return INVALID_HANDLE_VALUE;
}

static HANDLE PollDisk;
static LPOVERLAPPED PollDone;

static DWORD WINAPI Poll(PVOID Context)
{
    ULONG Number, Which;

    while (!StopPoll)
    {
        if (ReadTouch(PollDisk, &Number, &Which) && Number != LastTouch) { LastTouch = Number; Finger = Which; Touch = TRUE; break; }
        Sleep(50);
    }
    SetEvent(PollDone->hEvent);
    return 0;
}

DWORD SensorBeginCapture(HANDLE Device, UCHAR Purpose, LPOVERLAPPED Overlapped)
{
    ReadTouch(Device, &LastTouch, &Finger); /* nobody was asked for the touches so far */
    Wanted = Purpose; StopPoll = FALSE; Touch = FALSE; PollDisk = Device; PollDone = Overlapped;
    Poller = CreateThread(NULL, 0, Poll, NULL, 0, NULL);
    return Poller ? 0 : GetLastError();
}

BOOLEAN SensorEndCapture(HANDLE Device, LPOVERLAPPED Overlapped, PCORE_SAMPLE Sample)
{
    ZeroMemory(Sample, sizeof(*Sample));
    StopPoll = TRUE; WaitForSingleObject(Poller, INFINITE); CloseHandle(Poller);
    if (!Touch) return FALSE;
    DPRINT1("fake finger: touch %lu with finger %lu, purpose %u\n", LastTouch, Finger, Wanted);
    if (!Finger) Sample->Reject = WINBIO_FP_POOR_QUALITY;
    else if (Wanted == WINBIO_PURPOSE_ENROLL)
    {
        if (!Candidate) Candidate = 1000 + Finger;
        if (Candidate != 1000 + Finger) Sample->Reject = WINBIO_FP_MERGE_FAILURE;
        else Sample->Remaining = --Missing;
    }
    else if (IndexOf(1000 + Finger) != Count) Sample->Template = 1000 + Finger;
    return TRUE;
}
