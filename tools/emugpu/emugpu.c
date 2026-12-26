/* For the emulator only: the render node of drivers/directx/qcomadreno with nothing behind it.
 * Buffers, imports, address spaces, queues and waits are the real code (client.c, memory.c, queue.c). A small command
 * processor in a thread walks the work and does what it writes to memory itself (fences, time stamps, copies of registers
 * and memory); nothing is drawn. With DelayUs in the service's registry key each submission takes that long. */
#include "client.c"
#include "queue.c"
#include <ntstrsafe.h>

/* Gives out and clears what the stand-in noted */
#define IOCTL_EMU_LOG   CTL_CODE(FILE_DEVICE_VIDEO, 0x9f0, METHOD_BUFFERED, FILE_ANY_ACCESS)

#define EMU_GPU_SIZE    0x40000
#define EMU_SMMU_SIZE   0x10000

typedef struct _EMU_WORK
{
    PADR_CLIENT Client;
    ULONG Count;
    QCOM_ADRENO_COMMAND Command[QCOM_ADRENO_MAX_COMMANDS];
} EMU_WORK, *PEMU_WORK;

static ULONG Register[0x10000];
static ULONG Delay;
static EMU_WORK Works[ADR_ENGINE_JOBS];
static volatile LONG Jobs, Turns, Abandoned;

static CHAR Log[0x8000];
static ULONG LogUsed;
static KSPIN_LOCK LogLock;

static
VOID
EmuLog(
    _In_z_ PCSTR Format,
    ...)
{
    CHAR Line[200];
    size_t Length;
    va_list Arguments;
    KIRQL Irql;

    va_start(Arguments, Format);
    RtlStringCbVPrintfA(Line, sizeof(Line), Format, Arguments);
    va_end(Arguments);
    if (!NT_SUCCESS(RtlStringCbLengthA(Line, sizeof(Line), &Length)))
        return;
    KeAcquireSpinLock(&LogLock, &Irql);
    if (LogUsed + Length < sizeof(Log))
    {
        RtlCopyMemory(Log + LogUsed, Line, Length);
        LogUsed += (ULONG)Length;
    }
    KeReleaseSpinLock(&LogLock, Irql);
}

/* The program's own mapping of an address of the GPU; the work runs in the program that sends it */
static PULONG
EmuMemory(PADR_CLIENT Client, ULONG64 Address, ULONG64 Bytes)
{
    static ULONG Last;
    ULONG Index, Tried;

    for (Tried = 0, Index = Last; Tried < Client->Capacity; ++Tried, ++Index)
    {
        PADR_BUFFER Buffer;

        if (Index >= Client->Capacity)
            Index = 0;
        Buffer = Client->Buffer[Index];
        if (Buffer && Buffer->UserAddress && Address >= Buffer->GpuAddress && Address + Bytes <= (ULONG64)Buffer->GpuAddress + Buffer->Size)
        {
            Last = Index;
            return (PULONG)((PUCHAR)Buffer->UserAddress + (Address - Buffer->GpuAddress));
        }
    }
    return NULL;
}

static ULONG64
EmuTime(VOID)
{
    return KeQueryInterruptTime() * 192 / 100;
}

static ULONG
EmuRead(ULONG Index)
{
    if (Index == ADR_CP_ALWAYS_ON_COUNTER || Index == ADR_CP_ALWAYS_ON_COUNTER + 1)
        return (ULONG)(EmuTime() >> (Index == ADR_CP_ALWAYS_ON_COUNTER ? 0 : 32));
    return Index < RTL_NUMBER_OF(Register) ? Register[Index] : 0;
}

#define EMU_ADDRESS(n) (p[n] | (ULONG64)p[(n) + 1] << 32)

static VOID
EmuRun(PADR_CLIENT Client, ULONG64 Address, ULONG Dwords, ULONG Depth)
{
    const ULONG *p = EmuMemory(Client, Address, (ULONG64)Dwords * 4), *End = p + Dwords;

    if (!p || Depth > 4)
    {
        EmuLog("no commands at %I64x (%lu dwords, depth %lu)\n", Address, Dwords, Depth);
        return;
    }
    while (p < End)
    {
        ULONG Header = *p++, Count, Index;
        PULONG d;

        if (Header >> 28 == 4)
        {
            Count = Header & 0x7f;
            for (Index = 0; Index < Count && p + Index < End; ++Index)
                if ((Header >> 8 & 0x3ffff) + Index < RTL_NUMBER_OF(Register))
                    Register[(Header >> 8 & 0x3ffff) + Index] = p[Index];
            p += Count;
            continue;
        }
        if (Header >> 28 != 7)
        {
            EmuLog("%08lx is no packet, at %I64x\n", Header, Address + ((ULONG_PTR)(p - 1) & 0xfff));
            return;
        }
        Count = Header & 0x3fff;
        if (p + Count > End)
            return;
        switch (Header >> 16 & 0x7f)
        {
            case 0x3f: /* CP_INDIRECT_BUFFER */
                EmuRun(Client, EMU_ADDRESS(0), p[2] & 0xfffff, Depth + 1);
                break;
            case 0x46: /* CP_EVENT_WRITE */
                if (Count >= 4 && (d = EmuMemory(Client, EMU_ADDRESS(1), 8)))
                {
                    if (p[0] & 0x40000000)
                        *(PULONG64)d = EmuTime();
                    else
                        *d = p[3];
                }
                break;
            case 0x3d: /* CP_MEM_WRITE */
                if (Count > 2 && (d = EmuMemory(Client, EMU_ADDRESS(0), (Count - 2) * 4)))
                    RtlCopyMemory(d, p + 2, (Count - 2) * 4);
                break;
            case 0x3e: /* CP_REG_TO_MEM */
            {
                ULONG Words = max(p[0] >> 18 & 0xfff, 1);

                if (p[0] & 0x40000000)
                    Words = (Words + 1) & ~1;
                if ((d = EmuMemory(Client, EMU_ADDRESS(1), Words * 4)))
                    for (Index = 0; Index < Words; ++Index)
                        d[Index] = EmuRead((p[0] & 0x3ffff) + Index) + (p[0] & 0x80000000 ? d[Index] : 0);
                break;
            }
            case 0x42: /* CP_MEM_TO_REG */
                Count = p[0] >> 19 & 0x7ff;
                if ((d = EmuMemory(Client, EMU_ADDRESS(1), Count * 4)))
                    for (Index = 0; Index < Count; ++Index)
                        if ((p[0] & 0x3ffff) + Index < RTL_NUMBER_OF(Register))
                            Register[(p[0] & 0x3ffff) + Index] = d[Index];
                Count = Header & 0x3fff;
                break;
            case 0x73: /* CP_MEM_TO_MEM */
            {
                ULONG Bytes = p[0] & 0x20000000 ? 8 : 4;
                ULONG64 Sum = 0;

                for (Index = 0; 3 + 2 * Index + 1 < Count; ++Index)
                {
                    PULONG s = EmuMemory(Client, EMU_ADDRESS(3 + 2 * Index), Bytes);
                    ULONG64 v = !s ? 0 : Bytes == 8 ? *(PULONG64)s : *s;

                    Sum += p[0] >> Index & 1 ? 0 - v : v;
                }
                if ((d = EmuMemory(Client, EMU_ADDRESS(1), Bytes)))
                {
                    if (Bytes == 8)
                        *(PULONG64)d = Sum;
                    else
                        *d = (ULONG)Sum;
                }
                break;
            }
            case 0x75: /* CP_MEMCPY */
            {
                PULONG s = EmuMemory(Client, EMU_ADDRESS(1), (ULONG64)p[0] * 4);

                if (s && (d = EmuMemory(Client, EMU_ADDRESS(3), (ULONG64)p[0] * 4)))
                    RtlMoveMemory(d, s, p[0] * 4);
                break;
            }
        }
        p += Count;
    }
}

static
VOID
EmuRunAll(
    _In_ PADR_CLIENT Client,
    _In_reads_(Count) const QCOM_ADRENO_COMMAND *Command,
    _In_ ULONG Count)
{
    ULONG Index;

    _SEH2_TRY
    {
        for (Index = 0; Index < Count; ++Index)
            EmuRun(Client, Command[Index].GpuAddress, Command[Index].Dwords, 0);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        EmuLog("the command processor failed: %lx\n", _SEH2_GetExceptionCode());
    }
    _SEH2_END;
}

/* Called with the queues locked */
ULONG
AdrRingRun(
    _Inout_ PADR_ADAPTER Adapter,
    _In_reads_(Count) const QCOM_ADRENO_COMMAND *Command,
    _In_ ULONG Count)
{
    static PADR_QUEUE Last;
    PEMU_WORK Work = &Works[++Adapter->Submitted % ADR_ENGINE_JOBS];

    if ((LONG)(Adapter->Submitted - *AdrFence(Adapter)) > ADR_ENGINE_JOBS)
        EmuLog("too much work at once\n");
    if (Last != Adapter->ActiveQueue)
    {
        Last = Adapter->ActiveQueue;
        ++Turns;
        if ((LONG)(Adapter->Submitted - 1 - *AdrFence(Adapter)) > 0)
            EmuLog("another program's work is under way\n");
    }
    Work->Client = CONTAINING_RECORD(Adapter->ActiveQueue, ADR_CLIENT, Queue);
    Work->Count = Count;
    RtlCopyMemory(Work->Command, Command, Count * sizeof(*Command));
    ++Jobs;
    KeSetEvent(&Adapter->WorkEvent, IO_NO_INCREMENT, FALSE);
    return Adapter->Submitted;
}

static
VOID
EmuCheck(
    _Inout_ PADR_ADAPTER Adapter,
    _In_ PEMU_WORK Work)
{
    ULONG Index;

    for (Index = 0; Index < Work->Count; ++Index)
    {
        ULONG Address = (ULONG)Work->Command[Index].GpuAddress, Page;
        ULONG End = Address + Work->Command[Index].Dwords * sizeof(ULONG) - 1;

        for (Page = Address >> PAGE_SHIFT; Page <= End >> PAGE_SHIFT; ++Page)
        {
            PADR_TABLE Table = Work->Client->Queue.Space.Root;
            ULONG Level;

            for (Level = 0; Table && Level < ADR_LEVELS - 1; ++Level)
                Table = Table->Child[AdrTableIndex((ULONG64)Page << PAGE_SHIFT, Level)];
            if (!Table || !(Table->Entries[AdrTableIndex((ULONG64)Page << PAGE_SHIFT, ADR_LEVELS - 1)] & 1))
            {
                EmuLog("command %lu reads the unmapped address %08lx\n", Index, Page << PAGE_SHIFT);
                ++Adapter->Report.Faults;
                break;
            }
        }
    }
}

static
VOID
NTAPI
EmuThread(
    _In_ PVOID Context)
{
    PADR_ADAPTER Adapter = Context;
    LONGLONG End, Frequency, Told = 0;
    KAPC_STATE State;
    PEMU_WORK Work;
    ULONG Fence;
    BOOLEAN Pending;
    KIRQL Irql;

    for (;;)
    {
        KeAcquireSpinLock(&Adapter->QueueLock, &Irql);
        Fence = *AdrFence(Adapter) + 1;
        Pending = (LONG)(Adapter->Submitted - Fence) >= 0;
        KeReleaseSpinLock(&Adapter->QueueLock, Irql);
        if (!Pending)
        {
            KeWaitForSingleObject(&Adapter->WorkEvent, Executive, KernelMode, FALSE, NULL);
            continue;
        }
        Work = &Works[Fence % ADR_ENGINE_JOBS];
        EmuCheck(Adapter, Work);
        End = KeQueryPerformanceCounter((PLARGE_INTEGER)&Frequency).QuadPart;
        if (End - Told > Frequency * 10)
        {
            Told = End;
            EmuLog("%ld submissions, %ld turns, %ld abandoned\n", Jobs, Turns, Abandoned);
        }
        End += Frequency * Delay / 1000000;
        while (Delay && Adapter->AbandonedQueue != &Work->Client->Queue && KeQueryPerformanceCounter(NULL).QuadPart < End)
            ZwYieldExecution();
        if (Adapter->AbandonedQueue != &Work->Client->Queue)
        {
            KeStackAttachProcess((PKPROCESS)Work->Client->Process, &State);
            EmuRunAll(Work->Client, Work->Command, Work->Count);
            KeUnstackDetachProcess(&State);
        }
        else
        {
            ++Abandoned;
        }
        *AdrFence(Adapter) = Fence;
        KeAcquireSpinLock(&Adapter->QueueLock, &Irql);
        AdrFeedEngine(Adapter);
        KeReleaseSpinLock(&Adapter->QueueLock, Irql);
    }
}

/* The thread reads the table of buffers without a lock, so it must not grow */
static
NTSTATUS
NTAPI
EmuCreate(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PFILE_OBJECT File = IoGetCurrentIrpStackLocation(Irp)->FileObject;
    NTSTATUS Status = AdrCreate(DeviceObject, Irp);

    if (NT_SUCCESS(Status))
    {
        PADR_CLIENT Client = File->FsContext;

        ASSERT(!Client->Buffer);
        Client->Buffer = ExAllocatePoolZero(NonPagedPoolNx, ADR_MAX_BUFFERS * sizeof(PVOID), ADR_TAG);
        Client->Capacity = Client->Buffer ? ADR_MAX_BUFFERS : 0;
    }
    return Status;
}

static
NTSTATUS
NTAPI
EmuDeviceControl(
    _In_ PDEVICE_OBJECT DeviceObject,
    _Inout_ PIRP Irp)
{
    PIO_STACK_LOCATION Stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG Code = Stack->Parameters.DeviceIoControl.IoControlCode, Length = Stack->Parameters.DeviceIoControl.OutputBufferLength;
    PADR_CLIENT Client = Stack->FileObject->FsContext;
    ULONG Submitted = Client->Queue.Submitted, Started = Client->Queue.Started, Finished = Client->Queue.Finished, Asked = 0;
    LONGLONG Begin, Frequency, Milliseconds;
    NTSTATUS Status;
    KIRQL Irql;

    if (Code == IOCTL_EMU_LOG)
    {
        KeAcquireSpinLock(&LogLock, &Irql);
        Length = min(Length, LogUsed);
        RtlCopyMemory(Irp->AssociatedIrp.SystemBuffer, Log, Length);
        LogUsed = 0;
        KeReleaseSpinLock(&LogLock, Irql);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        Irp->IoStatus.Information = Length;
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
        return STATUS_SUCCESS;
    }
    if (Code == IOCTL_QCOM_ADRENO_WAIT)
        Asked = ((PQCOM_ADRENO_WAIT)Irp->AssociatedIrp.SystemBuffer)->Fence;
    Begin = KeQueryPerformanceCounter((PLARGE_INTEGER)&Frequency).QuadPart;
    Status = AdrDeviceControl(DeviceObject, Irp);
    Milliseconds = (KeQueryPerformanceCounter(NULL).QuadPart - Begin) * 1000 / Frequency;
    if (Milliseconds >= 50 || (!NT_SUCCESS(Status) && Status != STATUS_IO_TIMEOUT))
        EmuLog("%lu.%lu call %lx: %lx after %lu ms, asked %lu, before: done %lu, started %lu, queued %lu; now %lu, %lu, %lu\n",
               HandleToUlong(PsGetCurrentProcessId()), HandleToUlong(PsGetCurrentThreadId()), (Code >> 2) & 0xfff, Status, (ULONG)Milliseconds, Asked,
               Finished, Started, Submitted, Client->Queue.Finished, Client->Queue.Started, Client->Queue.Submitted);
    return Status;
}

static
VOID
EmuPublish(VOID)
{
    static const WCHAR OpenGlDriver[] = L"mesa_gallium.dll";
    UNICODE_STRING Path =
        RTL_CONSTANT_STRING(L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\RenderNode");
    UNICODE_STRING Name = RTL_CONSTANT_STRING(L"OpenGLDriverName");
    OBJECT_ATTRIBUTES Attributes;
    HANDLE Key;

    InitializeObjectAttributes(&Attributes, &Path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);
    if (NT_SUCCESS(ZwCreateKey(&Key, KEY_SET_VALUE, &Attributes, 0, NULL, REG_OPTION_VOLATILE, NULL)))
    {
        ZwSetValueKey(Key, &Name, 0, REG_SZ, (PVOID)OpenGlDriver, sizeof(OpenGlDriver));
        ZwClose(Key);
    }
}

NTSTATUS
NTAPI
DriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING Name = RTL_CONSTANT_STRING(QCOM_ADRENO_DEVICE_NAME);
    UNICODE_STRING Link = RTL_CONSTANT_STRING(QCOM_ADRENO_DOS_DEVICE_NAME);
    RTL_QUERY_REGISTRY_TABLE Table[2] = { { 0 } };
    PADR_ADAPTER Adapter;
    PDEVICE_OBJECT Device;
    HANDLE Thread;
    NTSTATUS Status;

    Table[0].Flags = RTL_QUERY_REGISTRY_DIRECT;
    Table[0].Name = L"DelayUs";
    Table[0].EntryContext = &Delay;
    Table[0].DefaultType = REG_NONE;
    RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, RegistryPath->Buffer, Table, NULL, NULL);
    Status = IoCreateDevice(DriverObject, sizeof(ADR_ADAPTER), &Name, FILE_DEVICE_VIDEO, FILE_DEVICE_SECURE_OPEN,
                            FALSE, &Device);
    if (!NT_SUCCESS(Status))
        return Status;
    Adapter = Device->DeviceExtension;
    RtlZeroMemory(Adapter, sizeof(*Adapter));
    Adapter->Self = Device;
    KeInitializeSpinLock(&LogLock);
    ExInitializeFastMutex(&Adapter->Lock);
    KeInitializeEvent(&Adapter->FenceEvent, NotificationEvent, FALSE);
    KeInitializeEvent(&Adapter->WorkEvent, SynchronizationEvent, FALSE);
    KeInitializeEvent(&Adapter->HangEvent, SynchronizationEvent, FALSE);
    KeInitializeSpinLock(&Adapter->QueueLock);
    InitializeListHead(&Adapter->Waiting);
    InitializeListHead(&Adapter->SharedJobs);
    InitializeListHead(&Adapter->GraphicsSpace.Tables);
    Adapter->Gpu.Size = EMU_GPU_SIZE;
    Adapter->Gpu.Base = ExAllocatePoolZero(NonPagedPoolNx, EMU_GPU_SIZE, ADR_TAG);
    Adapter->Smmu.Size = EMU_SMMU_SIZE;
    Adapter->Smmu.Base = ExAllocatePoolZero(NonPagedPoolNx, EMU_SMMU_SIZE, ADR_TAG);
    Adapter->KernelMdl = AdrAllocatePages(ADR_KERNEL_SIZE, MmCached);
    if (!Adapter->Gpu.Base || !Adapter->Smmu.Base || !Adapter->KernelMdl)
        return STATUS_INSUFFICIENT_RESOURCES;
    Adapter->Kernel = MmGetSystemAddressForMdlSafe(Adapter->KernelMdl, NormalPagePriority);
    if (!Adapter->Kernel)
        return STATUS_INSUFFICIENT_RESOURCES;
    RtlZeroMemory(Adapter->Kernel, ADR_KERNEL_SIZE);
    Status = AdrSpaceCreate(&Adapter->GraphicsSpace);
    if (!NT_SUCCESS(Status))
        return Status;
    Adapter->Coherent = TRUE;
    Adapter->Report.State = QcomAdrenoReady;
    Status = PsCreateSystemThread(&Thread, THREAD_ALL_ACCESS, NULL, NULL, NULL, EmuThread, Adapter);
    if (!NT_SUCCESS(Status))
        return Status;
    ZwClose(Thread);
    DriverObject->MajorFunction[IRP_MJ_CREATE] = EmuCreate;
    DriverObject->MajorFunction[IRP_MJ_CLEANUP] = AdrCleanup;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = AdrClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = EmuDeviceControl;
    Status = IoCreateSymbolicLink(&Link, &Name);
    if (NT_SUCCESS(Status))
        EmuPublish();
    Device->Flags &= ~DO_DEVICE_INITIALIZING;
    EmuLog("ready (%lx), a submission takes %lu us\n", Status, Delay);
    return Status;
}
