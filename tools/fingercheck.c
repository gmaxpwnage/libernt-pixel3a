/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Uses the fingerprint sensor. usage: fingercheck info | cancel <rounds> | enroll | match <touches> | delete
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winbio_ioctl.h>
#include "../libernt/drivers/biometrics/qcomfp/fingerprint.h"

static HANDLE Device;

/* At once, so that a test that stops shows how far it got */
static void Say(const char *Format, ...)
{
    char Text[600];
    DWORD Done;
    va_list List;

    va_start(List, Format);
    _vsnprintf(Text, sizeof(Text) - 1, Format, List);
    va_end(List);
    Text[sizeof(Text) - 1] = 0;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), Text, (DWORD)strlen(Text), &Done, NULL);
}
static int Failures;

#define CHECK(x) do { if (!(x)) { ++Failures; Say("FAIL line %d: %s (error %lu)\n", __LINE__, #x, GetLastError()); } } while (0)

static HANDLE Open(void)
{
    HDEVINFO Set = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_BIOMETRIC_READER, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA Interface = { sizeof(Interface) };
    union { SP_DEVICE_INTERFACE_DETAIL_DATA_W Detail; BYTE Bytes[1024]; } Path;

    if (Set == INVALID_HANDLE_VALUE || !SetupDiEnumDeviceInterfaces(Set, NULL, &GUID_DEVINTERFACE_BIOMETRIC_READER, 0, &Interface))
        return INVALID_HANDLE_VALUE;
    Path.Detail.cbSize = sizeof(Path.Detail);
    if (!SetupDiGetDeviceInterfaceDetailW(Set, &Interface, &Path.Detail, sizeof(Path), NULL, NULL))
        return INVALID_HANDLE_VALUE;
    SetupDiDestroyDeviceInfoList(Set);
    return CreateFileW(Path.Detail.DevicePath, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
}

/* Returns the number of bytes, or -1 */
static int Control(DWORD Code, const void *In, DWORD InSize, void *Out, DWORD OutSize, DWORD Limit)
{
    OVERLAPPED Wait = { 0 };
    DWORD Done = 0, Error;
    BOOL Good;

    Wait.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    Good = DeviceIoControl(Device, Code, (void *)In, InSize, Out, OutSize, NULL, &Wait);
    if (!Good && GetLastError() == ERROR_IO_PENDING && WaitForSingleObject(Wait.hEvent, Limit) == WAIT_TIMEOUT)
        CancelIoEx(Device, &Wait);
    Good = GetOverlappedResult(Device, &Wait, &Done, TRUE);
    Error = GetLastError();
    CloseHandle(Wait.hEvent);
    SetLastError(Error);
    return Good ? (int)Done : -1;
}

static int Capture(UCHAR Purpose, DWORD Limit, WINBIO_CAPTURE_DATA *Head, FINGER_SAMPLE *Sample)
{
    WINBIO_CAPTURE_PARAMETERS Parameters = { sizeof(Parameters), Purpose };
    BYTE Buffer[1024];
    WINBIO_BIR *Blocks;
    int Size;

    memset(Sample, 0, sizeof(*Sample));
    memset(Head, 0, sizeof(*Head));
    Size = Control(IOCTL_BIOMETRIC_CAPTURE_DATA, &Parameters, sizeof(Parameters), Buffer, sizeof(Buffer), Limit);
    if (Size < (int)sizeof(*Head))
        return 0;
    memcpy(Head, Buffer, sizeof(*Head));
    Blocks = (WINBIO_BIR *)((WINBIO_CAPTURE_DATA *)Buffer)->CaptureData.Data;
    memcpy(Sample, (BYTE *)Blocks + Blocks->VendorDataBlock.Offset, sizeof(*Sample));
    return 1;
}

static int Ready(void)
{
    WINBIO_DIAGNOSTICS State;
    int Try;

    for (Try = 0; Try < 600; ++Try)
    {
        memset(&State, 0, sizeof(State));
        if (Control(IOCTL_BIOMETRIC_GET_SENSOR_STATUS, NULL, 0, &State, sizeof(State), 5000) < 0)
            break;
        if (State.SensorStatus != WINBIO_SENSOR_BUSY)
            break;
        Sleep(100);
    }
    Say("sensor status %lu after %d00 ms\n", State.SensorStatus, Try);
    return State.SensorStatus == WINBIO_SENSOR_READY;
}

static void List(FINGER_TEMPLATES *Fingers)
{
    ULONG Index;

    CHECK(Control(IOCTL_FINGER_LIST, NULL, 0, Fingers, sizeof(*Fingers), 5000) == sizeof(*Fingers));
    Say("%lu finger(s)", Fingers->Count);
    for (Index = 0; Index < Fingers->Count && Index < FINGER_LIMIT; ++Index)
        Say(" #%lu", Index + 1);
    Say("\n");
}

static void Info(void)
{
    WINBIO_SENSOR_ATTRIBUTES Attributes;
    FINGER_TEMPLATES Fingers = { 0 };
    WINBIO_CAPTURE_DATA Head;
    FINGER_SAMPLE Sample;
    DWORD Size = 0;

    CHECK(Control(IOCTL_BIOMETRIC_GET_ATTRIBUTES, NULL, 0, &Size, sizeof(Size), 5000) == sizeof(Size) && Size == sizeof(Attributes));
    CHECK(Control(IOCTL_BIOMETRIC_GET_ATTRIBUTES, NULL, 0, &Attributes, sizeof(Attributes), 5000) == sizeof(Attributes));
    Say("%ls %ls, type %lu, capabilities %lx\n", Attributes.ManufacturerName, Attributes.ModelName, Attributes.SensorType,
           Attributes.Capabilities);
    CHECK(Control(IOCTL_BIOMETRIC_CAPTURE_DATA, NULL, 0, NULL, 0, 5000) == -1);
    CHECK(Capture(WINBIO_PURPOSE_ENROLL, 5000, &Head, &Sample) && FAILED(Head.WinBioHresult));
    CHECK(Control(IOCTL_FINGER_COMMIT_ENROLL, NULL, 0, &Size, sizeof(Size), 5000) == -1);
    List(&Fingers);
}

/* Nobody touches the sensor here */
static void Cancel(int Rounds)
{
    WINBIO_BLANK_PAYLOAD Blank;
    WINBIO_CAPTURE_DATA Head;
    FINGER_SAMPLE Sample;
    int Round, Before = Failures;
    ULONGLONG Start = GetTickCount64();

    for (Round = 0; Round < Rounds && Failures == Before; ++Round)
    {
        CHECK(!Capture(WINBIO_PURPOSE_IDENTIFY, 30, &Head, &Sample) && GetLastError() == ERROR_OPERATION_ABORTED);
        CHECK(Control(IOCTL_FINGER_BEGIN_ENROLL, NULL, 0, NULL, 0, 5000) == 0);
        CHECK(!Capture(WINBIO_PURPOSE_ENROLL, 30, &Head, &Sample));
        CHECK(Control(IOCTL_BIOMETRIC_RESET, NULL, 0, &Blank, sizeof(Blank), 5000) == sizeof(Blank) && Blank.WinBioHresult == S_OK);
        CHECK(Capture(WINBIO_PURPOSE_ENROLL, 5000, &Head, &Sample) && FAILED(Head.WinBioHresult));
    }
    Say("%d of %d rounds, %llu ms\n", Round, Rounds, GetTickCount64() - Start);
}

static void Enroll(void)
{
    WINBIO_CAPTURE_DATA Head;
    FINGER_SAMPLE Sample = { 0 };
    FINGER_TEMPLATE Finger;
    int Touch;

    CHECK(Control(IOCTL_FINGER_BEGIN_ENROLL, NULL, 0, NULL, 0, 5000) == 0);
    for (Touch = 1; Touch <= 40; ++Touch)
    {
        if (!Capture(WINBIO_PURPOSE_ENROLL, 60000, &Head, &Sample) || FAILED(Head.WinBioHresult))
            break;
        Say("touch %d: status %lu, reject %lu, result %ld, remaining %ld\n", Touch, Head.SensorStatus, Head.RejectDetail,
               Sample.Result, (long)Sample.Remaining);
        if (Head.SensorStatus == WINBIO_SENSOR_ACCEPT && !Sample.Remaining)
            break;
    }
    CHECK(Control(IOCTL_FINGER_COMMIT_ENROLL, NULL, 0, &Finger, sizeof(Finger), 30000) == sizeof(Finger) && Finger.Template);
}

static void Match(int Touches)
{
    WINBIO_CAPTURE_DATA Head;
    FINGER_SAMPLE Sample;
    int Touch;

    for (Touch = 1; Touch <= Touches; ++Touch)
    {
        if (!Capture(WINBIO_PURPOSE_IDENTIFY, 60000, &Head, &Sample))
        {
            Say("touch %d: none\n", Touch);
            continue;
        }
        Say("touch %d: status %lu, reject %lu, result %ld, %s\n", Touch, Head.SensorStatus, Head.RejectDetail, Sample.Result,
               Sample.Template ? "MATCH" : "no match");
    }
}

int main(int argc, char **argv)
{
    const char *Order = argc > 1 ? argv[1] : "info";
    FINGER_TEMPLATES Fingers = { 0 };
    ULONG Index;
    int Try;

    for (Try = 0; Try < 30 && (Device = Open()) == INVALID_HANDLE_VALUE; ++Try)
        Sleep(1000);
    if (Device == INVALID_HANDLE_VALUE)
    {
        Say("no sensor, error %lu\n", GetLastError());
        return 1;
    }
    if (!Ready())
        return 1;
    if (!strcmp(Order, "info"))
        Info();
    else if (!strcmp(Order, "cancel"))
        Cancel(argc > 2 ? atoi(argv[2]) : 20);
    else if (!strcmp(Order, "enroll"))
        Enroll();
    else if (!strcmp(Order, "match"))
        Match(argc > 2 ? atoi(argv[2]) : 3);
    else if (!strcmp(Order, "delete"))
    {
        List(&Fingers);
        for (Index = 0; Index < Fingers.Count; ++Index)
            CHECK(Control(IOCTL_FINGER_DELETE, &Fingers.Templates[Index], sizeof(ULONG), NULL, 0, 10000) == 0);
        List(&Fingers);
        CHECK(!Fingers.Count);
    }
    Say("%s: %s\n", Order, Failures ? "FAILED" : "passed");
    return Failures != 0;
}
