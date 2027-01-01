/* Check of memory that the GPU shares with others: a surface that was freed is out of its reach, and a wait for
 * the processor's turn covers the work of other clients. Runs on the phone and with the stand-in GPU */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <d3dkmthk.h>
#include <libernt/drivers/qcomadreno.h>
#include <libernt/drivers/directx/softgpu_2d_shared.h>

#define PAGE    4096
#define SIDE    256
#define BYTES   (SIDE * SIDE * 4)
#define WRITES  300

static int Bad;

static void Result(const char *What, int Good, ULONG64 Detail)
{
    printf("%-60s %s (%I64x)\n", What, Good ? "OK" : "FAILED", Detail);
    Bad += !Good;
}

static BOOL Call(HANDLE Device, DWORD Code, void *Buffer, DWORD In, DWORD Out)
{
    DWORD Done;
    return DeviceIoControl(Device, Code, Buffer, In, Buffer, Out, &Done, NULL);
}

static ULONG Odd(ULONG Value) { Value ^= Value >> 16; Value ^= Value >> 8; Value ^= Value >> 4; return (~0x6996UL >> (Value & 15)) & 1; }
static ULONG Packet(ULONG Opcode, ULONG Count) { return 0x70000000 | Count | Odd(Count) << 15 | Opcode << 16 | Odd(Opcode) << 23; }

static ULONG Submit(HANDLE Device, const QCOM_ADRENO_BO *Commands, ULONG First, ULONG Dwords, ULONG Shared)
{
    QCOM_ADRENO_SUBMIT S = { .Count = 1, .SharedCount = Shared != 0, .Shared = { Shared }, .Command = { { Commands->GpuAddress + First * 4, Dwords, 0 } } };
    return Call(Device, IOCTL_QCOM_ADRENO_SUBMIT, &S, sizeof(S), sizeof(S)) ? S.Fence : 0;
}

static BOOL Wait(HANDLE Device, ULONG Fence)
{
    QCOM_ADRENO_WAIT W = { Fence, 3000 };
    return Fence && Call(Device, IOCTL_QCOM_ADRENO_WAIT, &W, sizeof(W), 0);
}

static DWORD WaitShared(HANDLE Device, ULONG Handle, ULONG Milliseconds)
{
    QCOM_ADRENO_BO_WAIT W = { Handle, Milliseconds };
    return Call(Device, IOCTL_QCOM_ADRENO_BO_WAIT, &W, sizeof(W), 0) ? 0 : GetLastError();
}

/* The GPU copies one value */
static ULONG Copy(HANDLE Device, const QCOM_ADRENO_BO *Commands, ULONG64 From, ULONG64 To, ULONG Shared)
{
    volatile ULONG *c = (volatile ULONG *)(ULONG_PTR)Commands->CpuAddress;
    c[0] = Packet(0x73, 5); c[1] = 0; c[2] = (ULONG)To; c[3] = (ULONG)(To >> 32); c[4] = (ULONG)From; c[5] = (ULONG)(From >> 32);
    return Wait(Device, Submit(Device, Commands, 0, 6, Shared));
}

static ULONG Faults(HANDLE Device)
{
    QCOM_ADRENO_QUERY Q = { 0 };
    Call(Device, IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q));
    return Q.Faults + Q.Restarts;
}

static void Surface(HANDLE Device, const QCOM_ADRENO_BO *Own)
{
    D3DKMT_OPENADAPTERFROMGDIDISPLAYNAME Open = { .DeviceName = L"\\\\.\\DISPLAY1" };
    D3DKMT_CREATEDEVICE Create = { 0 };
    SOFTGPU_SWD3D_ALLOCATION_DATA Private = { 0 };
    D3DDDI_ALLOCATIONINFO Info = { 0 };
    D3DKMT_CREATEALLOCATION Allocate = { 0 };
    D3DKMT_LOCK Lock = { 0 };
    D3DKMT_UNLOCK Unlock = { 0 };
    D3DKMT_DESTROYALLOCATION Destroy = { 0 };
    QCOM_ADRENO_BO Import = { 0 };
    volatile ULONG *Answer = (volatile ULONG *)(ULONG_PTR)(Own->CpuAddress + PAGE);
    ULONG Before = Faults(Device), Index, Strange = 0;
    MEMORY_BASIC_INFORMATION Region = { 0 };
    NTSTATUS Status;

    Status = D3DKMTOpenAdapterFromGdiDisplayName(&Open);
    Create.hAdapter = Open.hAdapter;
    if (Status >= 0) Status = D3DKMTCreateDevice(&Create);
    Private.Width = Private.Height = SIDE;
    Private.BitsPerPixel = 32;
    Private.Magic = SOFTGPU_SWD3D_ALLOCATION_MAGIC;
    Private.Version = SOFTGPU_SWD3D_ALLOCATION_VERSION;
    Private.ByteSize = BYTES;
    Private.Stride = SIDE * 4;
    Private.ResourceDimension = 3;
    Private.BindFlags = 0x28;
    Private.MiscFlags = 0x2;
    Private.Format = 87;
    Private.SampleCount = Private.MipLevels = Private.ArraySize = Private.Depth = 1;
    Info.pPrivateDriverData = &Private;
    Info.PrivateDriverDataSize = sizeof(Private);
    Info.VidPnSourceId = D3DDDI_ID_UNINITIALIZED;
    Allocate.hDevice = Create.hDevice;
    Allocate.NumAllocations = 1;
    Allocate.pAllocationInfo = &Info;
    if (Status >= 0) Status = D3DKMTCreateAllocation(&Allocate);
    Lock.hDevice = Create.hDevice;
    Lock.hAllocation = Info.hAllocation;
    if (Status >= 0) Status = D3DKMTLock(&Lock);
    Result("a surface in display memory", Status >= 0, (ULONG)Status);
    if (Status < 0) return;
    for (Index = 0; Index < BYTES / 4; ++Index) ((volatile ULONG *)Lock.pData)[Index] = 0x12340000 + Index;
    Import.Size = BYTES;
    Import.CpuAddress = (ULONG_PTR)Lock.pData;
    Import.Flags = QCOM_ADRENO_BO_COHERENT;
    Result("the GPU gets to use it", Call(Device, IOCTL_QCOM_ADRENO_BO_IMPORT, &Import, sizeof(Import), sizeof(Import)), GetLastError());
    Answer[0] = 0xdead;
    Result("a copy from it", Copy(Device, Own, Import.GpuAddress + 2 * PAGE, Own->GpuAddress + PAGE, Import.Handle) && Answer[0] == 0x12340800, Answer[0]);

    Unlock.hDevice = Create.hDevice;
    Unlock.NumAllocations = 1;
    Unlock.phAllocations = &Info.hAllocation;
    D3DKMTUnlock(&Unlock);
    Destroy.hDevice = Create.hDevice;
    Destroy.phAllocationList = &Info.hAllocation;
    Destroy.AllocationCount = 1;
    Status = D3DKMTDestroyAllocation(&Destroy);
    Result("the surface is freed", Status >= 0, (ULONG)Status);
    /* The kernel frees it a little later. The GPU has to lose it no later than the program itself */
    for (Index = 0; Index < 5000 && VirtualQuery(Lock.pData, &Region, sizeof(Region)) && Region.State != MEM_FREE; ++Index)
    {
        ULONG Seen;
        Answer[0] = 0xdead;
        Copy(Device, Own, Import.GpuAddress, Own->GpuAddress + PAGE, Import.Handle);
        Seen = Answer[0];
        if (Seen != 0x12340000 && Seen != 0) ++Strange;
        Sleep(1);
    }
    Result("the program loses it", Region.State == MEM_FREE, Index);
    Result("the GPU saw the surface or nothing until then", !Strange, Strange);
    for (Index = 0; Index < 4; ++Index)
    {
        ULONG Page = Index * (BYTES / PAGE - 1) / 3;
        Answer[0] = 0xdead;
        Copy(Device, Own, Import.GpuAddress + Page * PAGE, Own->GpuAddress + PAGE, Import.Handle);
        Result("the GPU no longer reads it", Answer[0] == 0, Answer[0]);
    }
    Answer[0] = 0xbad;
    Copy(Device, Own, Own->GpuAddress + PAGE, Import.GpuAddress, Import.Handle);
    Result("no fault or restart came of it", Faults(Device) == Before, Faults(Device) - Before);
    Result("the buffer can be closed", Call(Device, IOCTL_QCOM_ADRENO_BO_CLOSE, &Import.Handle, sizeof(ULONG), 0), GetLastError());
}

static void Turns(HANDLE *Device, const QCOM_ADRENO_BO *Own)
{
    volatile ULONG *Memory = VirtualAlloc(NULL, PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), *c = (volatile ULONG *)(ULONG_PTR)Own->CpuAddress;
    QCOM_ADRENO_BO Import[2] = { { 0 } };
    ULONG Index, Round, Mode, Busy = 0, Wrong = 0, Errors = 0;

    for (Index = 0; Index < 2; ++Index)
    {
        Import[Index].Size = PAGE;
        Import[Index].CpuAddress = (ULONG_PTR)Memory;
        Import[Index].Flags = QCOM_ADRENO_BO_COHERENT;
        if (!Call(Device[Index], IOCTL_QCOM_ADRENO_BO_IMPORT, &Import[Index], sizeof(Import[Index]), sizeof(Import[Index]))) ++Errors;
    }
    Result("two clients share memory", !Errors, GetLastError());
    Result("nobody works on it", WaitShared(Device[1], Import[1].Handle, 0) == 0, 0);
    /* Writes of the command processor may land after the fence unless it waits for them. Mode 0 shows that with the program's own
     * fence and no such wait, mode 1 is the test */
    for (Mode = 0; Mode < 2; ++Mode)
    {
        ULONG Part = WRITES / 10, Dwords = 4 * Part + Mode, Late = 0;
        Busy = Wrong = Errors = 0;
        for (Index = 0; Index < WRITES; ++Index)
        {
            ULONG At = Index / Part * Dwords + Index % Part * 4;
            c[At] = Packet(0x3d, 3);
            c[At + 1] = (ULONG)Import[0].GpuAddress;
            c[At + 2] = (ULONG)(Import[0].GpuAddress >> 32);
            c[At + 3] = Index + 1;
            if (Mode) c[Index / Part * Dwords + Dwords - 1] = Packet(0x12, 0);
        }
        for (Round = 0; Round < 200; ++Round)
        {
            ULONG Fence = 0, Turn;
            Memory[0] = 0;
            for (Index = 0; Index < 10; ++Index)
                if (!(Fence = Submit(Device[0], Own, Index * Dwords, Dwords, Import[0].Handle))) ++Errors;
            Busy += WaitShared(Device[1], Import[1].Handle, 0) != 0;
            if (Mode ? WaitShared(Device[1], Import[1].Handle, 3000) != 0 : !Wait(Device[0], Fence)) ++Errors;
            if (Memory[0] == WRITES) continue;
            ++Wrong;
            for (Turn = 0; Turn < 1000000 && Memory[0] != WRITES; ++Turn) YieldProcessor();
            Late += Memory[0] == WRITES;
        }
        if (!Mode) { printf("own fence, no wait for writes: %lu of 200 came late, %lu errors\n", Late, Errors); continue; }
        Result("the other client's work was seen", Busy != 0, Busy);
        Result("the wait ends after that work", !Wrong && !Errors, Wrong << 16 | Errors);
    }
    Index = 0;
    Result("a wait needs an imported buffer", WaitShared(Device[1], 0, 0) == ERROR_INVALID_PARAMETER && WaitShared(Device[0], Own->Handle, 0) == ERROR_INVALID_PARAMETER, 0);
}

int main(void)
{
    HANDLE Device[2];
    QCOM_ADRENO_BO Own = { .Size = 4 * PAGE };
    ULONG Index;

    for (Index = 0; Index < 2; ++Index)
    {
        Device[Index] = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (Device[Index] == INVALID_HANDLE_VALUE) { printf("the driver is not there: %lu\n", GetLastError()); return 1; }
    }
    if (!Call(Device[0], IOCTL_QCOM_ADRENO_BO_CREATE, &Own, sizeof(Own), sizeof(Own))) { printf("no buffer: %lu\n", GetLastError()); return 1; }
    Surface(Device[0], &Own);
    Turns(Device, &Own);
    printf("sharecheck: %d FAILED\n", Bad);
    if (!getenv("NOPAUSE")) system("pause");
    return Bad;
}
