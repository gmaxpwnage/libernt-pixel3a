/*
 * PROJECT:     LiberNT tests for the Pixel 3a
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Reads the HID sensors. usage: sensorcheck [seconds for each sensor] [milliseconds between samples] [usage, hexadecimal]
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <stdio.h>
#include <stdlib.h>

#define PAGE 0x20

static void Select(PHIDP_PREPARSED_DATA Data, char *Report, ULONG Length, USAGE First, USAGE Last, USAGE Wanted)
{
    ULONG Count;
    USAGE Usage;

    for (Usage = First; Usage <= Last; ++Usage)
    {
        Count = 1;
        HidP_UnsetUsages(HidP_Feature, PAGE, 0, &Usage, &Count, Data, Report, Length);
    }
    Count = 1;
    if (HidP_SetUsages(HidP_Feature, PAGE, 0, &Wanted, &Count, Data, Report, Length) != HIDP_STATUS_SUCCESS)
        printf("  no setting %x\n", Wanted);
}

static void Switch(HANDLE File, PHIDP_PREPARSED_DATA Data, const HIDP_CAPS *Caps, UCHAR Id, ULONG Interval, BOOL On)
{
    char Report[64] = { (char)Id };
    ULONG Length = Caps->FeatureReportByteLength;

    if (!HidD_GetFeature(File, Report, Length))
        printf("  settings not read: %lu\n", GetLastError());
    HidP_SetUsageValue(HidP_Feature, PAGE, 0, 0x30e, Interval, Data, Report, Length);
    Select(Data, Report, Length, 0x850, 0x855, On ? 0x851 : 0x855);
    Select(Data, Report, Length, 0x840, 0x845, On ? 0x841 : 0x840);
    if (!HidD_SetFeature(File, Report, Length))
        printf("  not switched: %lu\n", GetLastError());
}

static void Sensor(HANDLE File, PHIDP_PREPARSED_DATA Data, const HIDP_CAPS *Caps, ULONG Seconds, ULONG Interval)
{
    HIDP_VALUE_CAPS Values[8];
    USHORT Many = 8;
    OVERLAPPED Over = { 0 };
    char Report[64];
    LONG First[8] = { 0 }, Last[8] = { 0 }, Low[8], High[8];
    ULONG Samples = 0, Start, Begin = 0, End = 0, Index;
    DWORD Got;

    HidP_GetValueCaps(HidP_Input, Values, &Many, Data);
    printf("sensor %x: input %u, feature %u bytes, %u values\n", Caps->Usage, Caps->InputReportByteLength, Caps->FeatureReportByteLength, Many);
    Switch(File, Data, Caps, Values[0].ReportID, Interval, TRUE);
    Over.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    for (Start = GetTickCount(); GetTickCount() - Start < Seconds * 1000;)
    {
        if (!ReadFile(File, Report, Caps->InputReportByteLength, &Got, &Over))
        {
            if (GetLastError() != ERROR_IO_PENDING) { printf("  read: %lu\n", GetLastError()); break; }
            if (WaitForSingleObject(Over.hEvent, 1000) == WAIT_TIMEOUT)
                CancelIo(File);
            if (!GetOverlappedResult(File, &Over, &Got, TRUE)) continue;
        }
        for (Index = 0; Index < Many; ++Index)
        {
            LONG Value = 0;

            HidP_GetUsageValue(HidP_Input, PAGE, 0, Values[Index].Range.UsageMin, (PULONG)&Value, Data, Report, Caps->InputReportByteLength);
            if (!Samples) First[Index] = Low[Index] = High[Index] = Value;
            Last[Index] = Value;
            if (Value < Low[Index]) Low[Index] = Value;
            if (Value > High[Index]) High[Index] = Value;
        }
        End = GetTickCount();
        if (!Samples++) Begin = End;
    }
    printf("  %lu samples, first after %lu ms, %lu ms apart\n", Samples, Samples ? Begin - Start : 0, Samples > 1 ? (End - Begin) / (Samples - 1) : 0);
    for (Index = 0; Samples && Index < Many; ++Index)
        printf("  value %x exponent %lu: first %ld last %ld lowest %ld highest %ld\n", Values[Index].Range.UsageMin, Values[Index].UnitsExp,
               First[Index], Last[Index], Low[Index], High[Index]);
    Switch(File, Data, Caps, Values[0].ReportID, Interval, FALSE);
    CloseHandle(Over.hEvent);
    fflush(NULL);
}

int main(int Count, char **Arguments)
{
    ULONG Seconds = Count > 1 ? atoi(Arguments[1]) : 3, Interval = Count > 2 ? atoi(Arguments[2]) : 100, Wanted = Count > 3 ? strtoul(Arguments[3], NULL, 16) : 0;
    SP_DEVICE_INTERFACE_DATA Interface = { sizeof(Interface) };
    union { SP_DEVICE_INTERFACE_DETAIL_DATA_W Detail; char Space[1024]; } Path;
    PHIDP_PREPARSED_DATA Data;
    HIDP_CAPS Caps;
    HDEVINFO Set;
    HANDLE File;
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
            if (Caps.UsagePage == PAGE && (!Wanted || Caps.Usage == Wanted))
                Sensor(File, Data, &Caps, Seconds, Interval);
            else if (Caps.UsagePage != PAGE)
                printf("other device %x/%x\n", Caps.UsagePage, Caps.Usage);
            HidD_FreePreparsedData(Data);
        }
        CloseHandle(File);
    }
    SetupDiDestroyDeviceInfoList(Set);
    return 0;
}
