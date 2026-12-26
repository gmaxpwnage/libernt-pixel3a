/*
 * Test driver for the Pixel 3a, not part of LiberNT. It keeps the kernel's debug output in memory that survives
 * a warm restart, for the test U-Boot to read, and restarts the phone when it hangs or the test time is over.
 *
 * Settings in Services\ramlog\Parameters: Log (address of the 1 MB console zone, 0 = ordinary memory), Watchdog
 * (address of the timer, 0 = none), Minutes (time limit, 0 = none), Screen, ScreenWidth, ScreenHeight, ScreenPitch,
 * Display (address of the display processor, 0 = the picture is always at Screen), StartMinutes (time limit for the
 * first program to use this driver, 0 = none).
 */

#include <ntifs.h>
#include <ndk/halfuncs.h>
#include <stdio.h>
#include "ramlog.h"

#define ZONE_SIZE           0x100000
#define ZONE_SIGNATURE      0x43474244  /* what pstore looks for */
#define WATCHDOG_RESET      0x04
#define WATCHDOG_ENABLE     0x08
#define WATCHDOG_STATUS     0x0c
#define WATCHDOG_BARK       0x10
#define WATCHDOG_BITE       0x14
#define WATCHDOG_HERTZ      32765
#define WATCHDOG_SECONDS    30
#define PET_SECONDS         5
/* From the start of the display processor */
#define DISPLAY_SIZE        0x90000
#define DISPLAY_LAYERS      0x01000
#define DISPLAY_STRIDE      0x04024
#define DISPLAY_SHOWN       0x040a4
#define DISPLAY_POINTER     0x24010
#define DISPLAY_SUM_CONTROL 0x44310
#define DISPLAY_SUM         0x44314

typedef struct _ZONE
{
    ULONG Signature;
    ULONG Start;
    ULONG Size;
    UCHAR Data[ZONE_SIZE - 3 * sizeof(ULONG)];
} ZONE, *PZONE;

static PZONE Zone;
static KSPIN_LOCK ZoneLock;
static BOOLEAN LineStart = TRUE;
/* The same line again and again is written once, with a count */
static UCHAR Line[2][512];
static ULONG LineLength[2], LineNow, LinePlace, LineSize, Repeats;
static PUCHAR Watchdog;
static KTIMER PetTimer;
static KDPC PetDpc;
static ULONGLONG Deadline, StartDeadline;
static volatile BOOLEAN Used;
static ULONG Settings[9];
static PWSTR SettingNames[] = { L"Log", L"Watchdog", L"Minutes", L"Screen", L"ScreenWidth", L"ScreenHeight", L"ScreenPitch", L"Display", L"StartMinutes" };
enum { SetLog, SetWatchdog, SetMinutes, SetScreen, SetScreenWidth, SetScreenHeight, SetScreenPitch, SetDisplay, SetStartMinutes };

static VOID Put(UCHAR Value)
{
    ULONG Start = Zone->Start;

    Zone->Data[Start] = Value;
    Zone->Start = ++Start == sizeof(Zone->Data) ? 0 : Start;
    if (Zone->Size < sizeof(Zone->Data))
        Zone->Size++;
}

static VOID PutNumber(ULONGLONG Value, ULONG Digits)
{
    UCHAR Text[20];
    ULONG Count = 0;

    do
    {
        Text[Count++] = (UCHAR)('0' + Value % 10);
        Value /= 10;
    } while (Value || Count < Digits);
    while (Count)
        Put(Text[--Count]);
}

static VOID PutTime(ULONGLONG Now)
{
    Put('[');
    PutNumber(Now / 1000, 1);
    Put('.');
    PutNumber(Now % 1000, 3);
    Put(']');
    Put(' ');
}

/* Debug output comes at every IRQL */
static VOID Append(const UCHAR *Text, ULONG Length)
{
    ULONGLONG Now = KeQueryInterruptTime() / 10000;
    KIRQL OldIrql;
    ULONG Index, Patience = 50000000;
    BOOLEAN Owned;

    KeRaiseIrql(HIGH_LEVEL, &OldIrql);
    /* A crash stops the other processors, one of them maybe in here */
    while (!(Owned = KeTryToAcquireSpinLockAtDpcLevel(&ZoneLock)) && --Patience)
        YieldProcessor();
    for (Index = 0; Index < Length; ++Index)
    {
        if (Text[Index] == '\r' || !Text[Index])
            continue;
        if (LineStart)
        {
            LinePlace = Zone->Start;
            LineSize = Zone->Size;
            LineLength[LineNow] = 0;
            PutTime(Now);
            LineStart = FALSE;
        }
        Put(Text[Index]);
        if (LineLength[LineNow] < sizeof(Line[0]))
            Line[LineNow][LineLength[LineNow]++] = Text[Index];
        if (Text[Index] != '\n')
            continue;
        LineStart = TRUE;
        if (LineLength[0] == LineLength[1] && RtlEqualMemory(Line[0], Line[1], LineLength[0]))
        {
            Zone->Start = LinePlace;
            Zone->Size = LineSize;
            Repeats++;
            continue;
        }
        if (Repeats)
        {
            ULONG Copy;

            Zone->Start = LinePlace;
            Zone->Size = LineSize;
            PutTime(Now);
            Put('(');
            PutNumber(Repeats, 1);
            Put('x');
            Put(')');
            Put('\n');
            PutTime(Now);
            for (Copy = 0; Copy < LineLength[LineNow]; ++Copy)
                Put(Line[LineNow][Copy]);
            if (Line[LineNow][LineLength[LineNow] - 1] != '\n')
                Put('\n');
            Repeats = 0;
        }
        LineNow ^= 1;
    }
    __dsb(_ARM64_BARRIER_SY);
    if (Owned)
        KeReleaseSpinLockFromDpcLevel(&ZoneLock);
    KeLowerIrql(OldIrql);
}

static VOID AppendText(PCSTR Text)
{
    Append((const UCHAR *)Text, (ULONG)strlen(Text));
}

/* DbgPrint itself is filtered in LiberNT */
static VOID Report(PCSTR Format, ...)
{
    CHAR Text[400];
    va_list Arguments;

    va_start(Arguments, Format);
    _vsnprintf(Text, sizeof(Text) - 1, Format, Arguments);
    va_end(Arguments);
    Text[sizeof(Text) - 1] = 0;
    AppendText(Text);
}

static VOID NTAPI Print(PSTRING Output, ULONG ComponentId, ULONG Level)
{
    UNREFERENCED_PARAMETER(ComponentId);
    UNREFERENCED_PARAMETER(Level);
    Append((const UCHAR *)Output->Buffer, Output->Length);
}

/* The firmware's restart leaves the memory alone; the watchdog's does not, it is only for a complete hang. */
static VOID Restart(PCSTR Why)
{
    AppendText(Why);
    HalReturnToFirmware(HalRebootRoutine);
}

static VOID NTAPI Pet(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2)
{
    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Context);
    UNREFERENCED_PARAMETER(Argument1);
    UNREFERENCED_PARAMETER(Argument2);
    if (Watchdog)
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_RESET), 1);
    if (Deadline && KeQueryInterruptTime() > Deadline)
        Restart("ramlog: the time for this run is over, restarting\n");
    if (StartDeadline && !Used && KeQueryInterruptTime() > StartDeadline)
        Restart("ramlog: no program has started, restarting\n");
}

/* The display processor's checksum of what it shows: it changes when parts of the picture are still in a cache only. */
static ULONG Checksum(PUCHAR Display)
{
    LARGE_INTEGER Delay = { .QuadPart = -500000 };

    WRITE_REGISTER_ULONG((PULONG)(Display + DISPLAY_SUM_CONTROL), 0x400);
    WRITE_REGISTER_ULONG((PULONG)(Display + DISPLAY_SUM_CONTROL), 0x80000101);
    KeDelayExecutionThread(KernelMode, FALSE, &Delay);
    return READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_SUM));
}

static VOID CleanCache(PUCHAR Start, SIZE_T Size)
{
    PUCHAR Line;

    for (Line = Start; Line < Start + Size; Line += 64)
        __asm__ __volatile__("dc cvac, %0" : : "r"(Line) : "memory");
    __dsb(_ARM64_BARRIER_SY);
}

static NTSTATUS ReadScreen(PIRP Irp, PIO_STACK_LOCATION Stack, PULONG_PTR Written)
{
    const RAMLOG_SCREEN *Request = Irp->AssociatedIrp.SystemBuffer;
    ULONG Width = Settings[SetScreenWidth], Height = Settings[SetScreenHeight], Pitch = Settings[SetScreenPitch];
    PHYSICAL_ADDRESS Address = { .QuadPart = Settings[SetScreen] }, DisplayAddress = { .QuadPart = Settings[SetDisplay] };
    ULONG Step, Row, Column, Before, After;
    PUCHAR Screen, Display = NULL;
    PULONG Output;

    if (Stack->Parameters.DeviceIoControl.InputBufferLength < sizeof(*Request) || !Irp->MdlAddress || !Settings[SetScreen])
        return STATUS_INVALID_PARAMETER;
    Step = Request->Step;
    if (!Step || Request->Width != Width / Step || Request->Height != Height / Step || !Request->Width || !Request->Height ||
        Stack->Parameters.DeviceIoControl.OutputBufferLength / sizeof(ULONG) / Request->Width < Request->Height)
    {
        return STATUS_INVALID_PARAMETER;
    }
    Output = MmGetSystemAddressForMdlSafe(Irp->MdlAddress, NormalPagePriority);
    if (Settings[SetDisplay] && (Display = MmMapIoSpace(DisplayAddress, DISPLAY_SIZE, MmNonCached)))
    {
        Address.QuadPart = READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_SHOWN));
        Pitch = READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_STRIDE)) & 0xffff;
    }
    Screen = MmMapIoSpace(Address, (SIZE_T)Pitch * Height, Address.QuadPart == Settings[SetScreen] ? MmWriteCombined : MmCached);
    if (!Output || !Screen)
    {
        if (Screen)
            MmUnmapIoSpace(Screen, (SIZE_T)Pitch * Height);
        if (Display)
            MmUnmapIoSpace(Display, DISPLAY_SIZE);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    if (Display)
    {
        Before = Checksum(Display);
        CleanCache(Screen, (SIZE_T)Pitch * Height);
        After = Checksum(Display);
        Report("ramlog: the display shows %lx, pitch %lu, layers %lx, pointer at %lx, checksum %lx, with clean caches %lx, address then %lx\n",
                 Address.LowPart, Pitch, READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_LAYERS)),
                 READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_POINTER)), Before, After, READ_REGISTER_ULONG((PULONG)(Display + DISPLAY_SHOWN)));
        MmUnmapIoSpace(Display, DISPLAY_SIZE);
    }
    for (Row = 0; Row < Height / Step; ++Row)
    {
        const ULONG *Source = (const ULONG *)(Screen + (SIZE_T)Row * Step * Pitch);

        for (Column = 0; Column < Width / Step; ++Column)
            *Output++ = Source[Column * Step];
    }
    MmUnmapIoSpace(Screen, (SIZE_T)Pitch * Height);
    *Written = (ULONG_PTR)(Height / Step) * (Width / Step) * sizeof(ULONG);
    return STATUS_SUCCESS;
}

static NTSTATUS NTAPI Dispatch(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION Stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG_PTR Written = 0;
    NTSTATUS Status = STATUS_SUCCESS;

    UNREFERENCED_PARAMETER(DeviceObject);
    Used = TRUE;
    if (Stack->MajorFunction == IRP_MJ_DEVICE_CONTROL)
    {
        switch (Stack->Parameters.DeviceIoControl.IoControlCode)
        {
            case IOCTL_RAMLOG_WRITE:
                Append(Irp->AssociatedIrp.SystemBuffer, Stack->Parameters.DeviceIoControl.InputBufferLength);
                break;
            case IOCTL_RAMLOG_RESTART:
                Restart("ramlog: a program asked for the restart\n");
                break;
            case IOCTL_RAMLOG_CRASH:
                KeBugCheckEx(MANUALLY_INITIATED_CRASH, 1, 2, 3, 4);
            case IOCTL_RAMLOG_READ:
            {
                PVOID Output = Irp->MdlAddress ? MmGetSystemAddressForMdlSafe(Irp->MdlAddress, NormalPagePriority) : NULL;

                if (!Output || Stack->Parameters.DeviceIoControl.OutputBufferLength < sizeof(*Zone))
                {
                    Status = STATUS_INVALID_PARAMETER;
                    break;
                }
                RtlCopyMemory(Output, Zone, sizeof(*Zone));
                Written = sizeof(*Zone);
                break;
            }
            case IOCTL_RAMLOG_SCREEN:
                Status = ReadScreen(Irp, Stack, &Written);
                break;
            default:
                Status = STATUS_INVALID_DEVICE_REQUEST;
                break;
        }
    }
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Written;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

static VOID ReadSettings(PUNICODE_STRING RegistryPath)
{
    RTL_QUERY_REGISTRY_TABLE Table[RTL_NUMBER_OF(Settings) + 2];
    WCHAR PathBuffer[260];
    ULONG Index;

    if (RegistryPath->Length >= sizeof(PathBuffer))
        return;
    RtlCopyMemory(PathBuffer, RegistryPath->Buffer, RegistryPath->Length);
    PathBuffer[RegistryPath->Length / sizeof(WCHAR)] = UNICODE_NULL;
    RtlZeroMemory(Table, sizeof(Table));
    Table[0].Flags = RTL_QUERY_REGISTRY_SUBKEY;
    Table[0].Name = L"Parameters";
    for (Index = 0; Index < RTL_NUMBER_OF(Settings); ++Index)
    {
        Table[Index + 1].Flags = RTL_QUERY_REGISTRY_DIRECT;
        Table[Index + 1].Name = SettingNames[Index];
        Table[Index + 1].EntryContext = &Settings[Index];
        Table[Index + 1].DefaultType = REG_NONE;
    }
    RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, PathBuffer, Table, NULL, NULL);
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING Name = RTL_CONSTANT_STRING(RAMLOG_DEVICE_NAME), Link = RTL_CONSTANT_STRING(RAMLOG_DOS_DEVICE_NAME);
    PHYSICAL_ADDRESS Address = { .QuadPart = 0 };
    PDEVICE_OBJECT Device;
    LARGE_INTEGER Due;
    NTSTATUS Status;

    ReadSettings(RegistryPath);
    Address.QuadPart = Settings[SetLog];
    Zone = Settings[SetLog] ? MmMapIoSpace(Address, ZONE_SIZE, MmWriteCombined)
                            : ExAllocatePoolWithTag(NonPagedPoolNx, ZONE_SIZE, 'gLmR');
    if (!Zone)
        return STATUS_INSUFFICIENT_RESOURCES;
    KeInitializeSpinLock(&ZoneLock);
    Zone->Start = 0;
    Zone->Size = 0;
    Zone->Signature = ZONE_SIGNATURE;
    AppendText("ramlog: LiberNT log starts\n");
    Status = DbgSetDebugPrintCallback(Print, TRUE);
    Report("ramlog: callback %lx, log %lx, watchdog %lx, limit %lu minutes, built " __DATE__ " " __TIME__ "\n", Status,
             Settings[SetLog], Settings[SetWatchdog], Settings[SetMinutes]);

    if (Settings[SetMinutes])
        Deadline = KeQueryInterruptTime() + Settings[SetMinutes] * 600000000ULL;
    if (Settings[SetStartMinutes])
        StartDeadline = KeQueryInterruptTime() + Settings[SetStartMinutes] * 600000000ULL;
    Address.QuadPart = Settings[SetWatchdog];
    if (Settings[SetWatchdog])
        Watchdog = MmMapIoSpace(Address, PAGE_SIZE, MmNonCached);
    if (Watchdog)
    {
        Report("ramlog: watchdog was %lx, bark %lx, bite %lx, status %lx\n", READ_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_ENABLE)),
                 READ_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_BARK)), READ_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_BITE)),
                 READ_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_STATUS)));
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_ENABLE), 0);
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_RESET), 1);
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_BARK), WATCHDOG_SECONDS * WATCHDOG_HERTZ);
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_BITE), WATCHDOG_SECONDS * WATCHDOG_HERTZ);
        WRITE_REGISTER_ULONG((PULONG)(Watchdog + WATCHDOG_ENABLE), 1);
    }
    KeInitializeTimerEx(&PetTimer, NotificationTimer);
    KeInitializeDpc(&PetDpc, Pet, NULL);
    Due.QuadPart = -10000000LL * PET_SECONDS;
    KeSetTimerEx(&PetTimer, Due, PET_SECONDS * 1000, &PetDpc);

    DriverObject->MajorFunction[IRP_MJ_CREATE] = Dispatch;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = Dispatch;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = Dispatch;
    Status = IoCreateDevice(DriverObject, 0, &Name, FILE_DEVICE_UNKNOWN, 0, FALSE, &Device);
    if (NT_SUCCESS(Status))
        IoCreateSymbolicLink(&Link, &Name);
    /* The callback stays, so the driver does as well */
    return STATUS_SUCCESS;
}
