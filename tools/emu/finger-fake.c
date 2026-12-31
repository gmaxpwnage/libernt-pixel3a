/* Pretended hardware under the real fingerprint driver of the phone, for the emulator: takes the place of everything but its driver.c.
 * Built by finger-build-fake.sh. The INF, the driver, the service and the adapters above it are the real ones.
 * Touches come from a small disk that the host writes to (tools/emu/finger-touch.sh): "FAKEFINGER <number of the touch> <finger>\n",
 * finger 0 is a touch that cannot be read. The fingers are kept in the second sector of that disk. */
#include "device.h"
#include <stdio.h>
#include <stdlib.h>
#define NDEBUG
#include <debug.h>

#define TOUCHES 4
#define FIRST_NUMBER 1000

static HANDLE Disk;
static __declspec(align(4096)) CHAR Sector[4096];
static ULONG Kept[QFP_TEMPLATE_LIMIT], Stored[QFP_TEMPLATE_LIMIT], Missing, Candidate, LastTouch, Finger;
static BOOLEAN Down;

static BOOLEAN Transfer(ULONG Number, BOOLEAN Write)
{
    LARGE_INTEGER Offset = { .QuadPart = Number * 512 };
    IO_STATUS_BLOCK Io;

    return NT_SUCCESS(Write ? ZwWriteFile(Disk, NULL, NULL, NULL, &Io, Sector, 512, &Offset, NULL) :
                              ZwReadFile(Disk, NULL, NULL, NULL, &Io, Sector, 512, &Offset, NULL));
}

static BOOLEAN ReadTouch(PULONG Number, PULONG Which)
{
    PCHAR Text = Sector + 11;

    if (!Transfer(0, FALSE) || memcmp(Sector, "FAKEFINGER ", 11)) return FALSE;
    for (*Number = 0; *Text >= '0' && *Text <= '9'; ++Text) *Number = *Number * 10 + *Text - '0';
    while (*Text == ' ') ++Text;
    for (*Which = 0; *Text >= '0' && *Text <= '9'; ++Text) *Which = *Which * 10 + *Text - '0';
    return TRUE;
}

static BOOLEAN FindDisk(VOID)
{
    OBJECT_ATTRIBUTES Attributes;
    UNICODE_STRING Name;
    IO_STATUS_BLOCK Io;
    WCHAR Path[40];
    ULONG Index;

    for (Index = 0; Index < 8; ++Index)
    {
        swprintf(Path, ARRAYSIZE(Path), L"\\??\\PhysicalDrive%lu", Index);
        RtlInitUnicodeString(&Name, Path);
        InitializeObjectAttributes(&Attributes, &Name, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);
        if (!NT_SUCCESS(ZwCreateFile(&Disk, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE, &Attributes, &Io, NULL, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NO_INTERMEDIATE_BUFFERING, NULL, 0)))
            continue;
        if (ReadTouch(&LastTouch, &Finger)) return TRUE;
        ZwClose(Disk);
    }
    Disk = NULL;
    return FALSE;
}

NTSTATUS QfpMapPins(PQFP_DEVICE Device, PDEVICE_OBJECT Physical) { return STATUS_SUCCESS; }
VOID QfpUnmapPins(PQFP_DEVICE Device) { }

NTSTATUS QfpHardwareStart(PQFP_DEVICE Device)
{
    LARGE_INTEGER Second = { .QuadPart = -10000000 };
    ULONG Try;

    for (Try = 0; Try < 30 && !FindDisk(); ++Try) KeDelayExecutionThread(KernelMode, FALSE, &Second);
    if (!Disk) return STATUS_NO_SUCH_DEVICE;
    QfpReadDatabase(&Device->Sensor.Client);
    return QfpFingerLoad(&Device->Sensor);
}

VOID QfpHardwareStop(PQFP_DEVICE Device) { if (Disk) ZwClose(Disk); Disk = NULL; }

BOOLEAN QfpLineIsHigh(PQFP_DEVICE Device)
{
    ULONG Number, Which;

    if (!Down) return TRUE;
    if (!ReadTouch(&Number, &Which) || Number == LastTouch) return FALSE;
    LastTouch = Number;
    Finger = Which;
    DPRINT1("fake finger: touch %lu with finger %lu\n", Number, Which);
    return TRUE;
}

NTSTATUS QfpFingerStep(PQFP_SENSOR Sensor, QFP_STEP Step, PLONG Result)
{
    Down = Step == QfpWaitFingerDown;
    if (Down) ReadTouch(&LastTouch, &Finger); /* nobody was asked for the touches so far */
    *Result = Step == QfpCaptureImage && !Finger ? QFP_RESULT_POOR_IMAGE : 0;
    return STATUS_SUCCESS;
}

NTSTATUS QfpReadDatabase(PQFP_CLIENT Client)
{
    if (!Transfer(1, FALSE)) return STATUS_IO_DEVICE_ERROR;
    RtlCopyMemory(Stored, Sector, sizeof(Stored));
    return STATUS_SUCCESS;
}

NTSTATUS QfpWriteDatabase(PQFP_CLIENT Client)
{
    RtlZeroMemory(Sector, 512);
    RtlCopyMemory(Sector, Stored, sizeof(Stored));
    return Transfer(1, TRUE) ? STATUS_SUCCESS : STATUS_IO_DEVICE_ERROR;
}

NTSTATUS QfpFingerLoad(PQFP_SENSOR Sensor) { RtlCopyMemory(Kept, Stored, sizeof(Kept)); return STATUS_SUCCESS; }
NTSTATUS QfpFingerStore(PQFP_SENSOR Sensor) { RtlCopyMemory(Stored, Kept, sizeof(Kept)); return STATUS_SUCCESS; }
NTSTATUS QfpKeeperAuthorizeEnroll(PQFP_SENSOR Sensor, const UCHAR *Secret) { return STATUS_SUCCESS; }
NTSTATUS QfpFingerBeginEnroll(PQFP_SENSOR Sensor) { Missing = TOUCHES; Candidate = 0; return STATUS_SUCCESS; }

NTSTATUS QfpFingerEnrollImage(PQFP_SENSOR Sensor, PLONG Result, PULONG Remaining)
{
    if (!Candidate) Candidate = Finger;
    *Result = 0;
    if (Candidate == Finger) --Missing;
    *Remaining = Missing;
    return STATUS_SUCCESS;
}

/* The lowest free number, so that the next finger gets that of a deleted one */
NTSTATUS QfpFingerEndEnroll(PQFP_SENSOR Sensor, PULONG Template)
{
    ULONG Index;

    for (Index = 0; Index < QFP_TEMPLATE_LIMIT && Kept[Index]; ++Index);
    if (Index == QFP_TEMPLATE_LIMIT) return STATUS_QUOTA_EXCEEDED;
    Kept[Index] = Candidate;
    *Template = FIRST_NUMBER + Index;
    DPRINT1("fake finger: finger %lu is number %lu\n", Candidate, *Template);
    return STATUS_SUCCESS;
}

NTSTATUS QfpFingerIdentify(PQFP_SENSOR Sensor, PLONG Result, PULONG Template, PBOOLEAN Changed)
{
    ULONG Index;

    *Result = 0; *Template = 0; *Changed = FALSE;
    for (Index = 0; Index < QFP_TEMPLATE_LIMIT; ++Index) if (Kept[Index] == Finger) *Template = FIRST_NUMBER + Index;
    return STATUS_SUCCESS;
}

NTSTATUS QfpFingerList(PQFP_SENSOR Sensor, PULONG Templates, PULONG Count)
{
    ULONG Index;

    for (*Count = 0, Index = 0; Index < QFP_TEMPLATE_LIMIT; ++Index) if (Kept[Index]) Templates[(*Count)++] = FIRST_NUMBER + Index;
    return STATUS_SUCCESS;
}

NTSTATUS QfpFingerDelete(PQFP_SENSOR Sensor, ULONG Template)
{
    if (Template - FIRST_NUMBER >= QFP_TEMPLATE_LIMIT || !Kept[Template - FIRST_NUMBER]) return STATUS_NOT_FOUND;
    DPRINT1("fake finger: number %lu deleted\n", Template);
    Kept[Template - FIRST_NUMBER] = 0;
    return STATUS_SUCCESS;
}
