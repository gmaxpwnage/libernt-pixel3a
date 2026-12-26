/* Check of the LiberNT Adreno render node, shown in a console window on the phone. */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <libernt/drivers/qcomadreno.h>

static BOOL Call(HANDLE Device, DWORD Code, void *Buffer, DWORD In, DWORD Out)
{
    DWORD Done;
    return DeviceIoControl(Device, Code, Buffer, In, Buffer, Out, &Done, NULL);
}

static int Query(HANDLE Device)
{
    QCOM_ADRENO_QUERY Q;
    int Tries;

    for (Tries = 0; Tries < 20 && Call(Device, IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q)) && Q.State != QcomAdrenoReady && !Q.StartStatus; ++Tries)
        Sleep(500);
    if (!Call(Device, IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q))) { printf("query failed: %lu\n", GetLastError()); return 0; }
    printf("state %lu  start status %08lx  chip %08lx  clock %lu MHz\nfence %lu of %lu  interrupts %lu  faults %lu  counter %I64u\n",
           Q.State, Q.StartStatus, Q.ChipId, Q.Frequency / 1000000, Q.Completed, Q.Submitted, Q.Interrupts, Q.Faults, Q.Timestamp);
    return Q.State == QcomAdrenoReady;
}

static int Write(HANDLE Device, QCOM_ADRENO_BO *Bo, ULONG Value)
{
    volatile ULONG *Memory = (volatile ULONG *)(ULONG_PTR)Bo->CpuAddress;
    QCOM_ADRENO_SUBMIT S = { .Count = 1, .Command = { { Bo->GpuAddress, 4, 0 } } };
    QCOM_ADRENO_WAIT W;

    Memory[0] = 0x703d8003;
    Memory[1] = (ULONG)Bo->GpuAddress + 4096;
    Memory[2] = 0;
    Memory[3] = Value;
    if (!Call(Device, IOCTL_QCOM_ADRENO_SUBMIT, &S, sizeof(S), sizeof(S))) { printf("submit failed: %lu\n", GetLastError()); return 0; }
    W.Fence = S.Fence;
    W.Milliseconds = 2000;
    if (!Call(Device, IOCTL_QCOM_ADRENO_WAIT, &W, sizeof(W), 0)) { printf("wait failed: %lu\n", GetLastError()); return 0; }
    if (Memory[1024] != Value) { printf("memory holds %08lx, not %08lx\n", Memory[1024], Value); return 0; }
    return 1;
}

static ULONG Odd(ULONG Value) { Value ^= Value >> 16; Value ^= Value >> 8; Value ^= Value >> 4; return (~0x6996UL >> (Value & 15)) & 1; }
static ULONG Packet(ULONG Opcode, ULONG Count) { return 0x70000000 | Count | Odd(Count) << 15 | Opcode << 16 | Odd(Opcode) << 23; }
static ULONG Set(ULONG Register, ULONG Count) { return 0x40000000 | Count | Odd(Count) << 7 | Register << 8 | Odd(Register) << 27; }

/* Programs that stop the GPU: it has to come back each time, and everyone else's commands have to go on */
static int Misbehave(HANDLE *Device, QCOM_ADRENO_BO *Bo)
{
    static const char *Name[] = { "writes a control register", "sends an unknown command", "runs into empty memory", "waits for ever" };
    volatile ULONG *Memory = (volatile ULONG *)(ULONG_PTR)Bo[0].CpuAddress;
    ULONG Kind, Index, Bad, Before, Good, All = 1;
    LARGE_INTEGER Start, End, Frequency;
    QCOM_ADRENO_QUERY Q;
    QCOM_ADRENO_WAIT W;

    QueryPerformanceFrequency(&Frequency);
    for (Kind = 0; Kind < 4; ++Kind)
    {
        QCOM_ADRENO_SUBMIT S = { .Count = 1, .Command = { { Bo[0].GpuAddress, 7, 0 } } };

        Call(Device[0], IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q));
        Before = Q.Restarts;
        for (Index = 0; Index < 7; ++Index) Memory[Index] = 0x70108000; /* no operation */
        if (Kind == 0) { Memory[0] = Set(0x500, 1); Memory[1] = 1; }
        if (Kind == 1) { Memory[0] = Packet(0x7f, 1); Memory[1] = 0; }
        if (Kind == 2) S.Command[0].GpuAddress = 0xf0000000;
        if (Kind == 3) { Memory[0] = Packet(0x3c, 6); Memory[1] = 0x13; Memory[2] = (ULONG)Bo[0].GpuAddress + 4096; Memory[3] = 0; Memory[4] = 0x12345678; Memory[5] = ~0u; Memory[6] = 16; }
        QueryPerformanceCounter(&Start);
        Bad = !Call(Device[0], IOCTL_QCOM_ADRENO_SUBMIT, &S, sizeof(S), sizeof(S)) ? GetLastError() : 0;
        W.Fence = S.Fence; W.Milliseconds = 15000;
        if (!Bad && !Call(Device[0], IOCTL_QCOM_ADRENO_WAIT, &W, sizeof(W), 0)) Bad = GetLastError();
        QueryPerformanceCounter(&End);
        Call(Device[0], IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q));
        for (Index = 0, Good = 1; Index < 100 && Good; ++Index) Good = Write(Device[Index & 1], &Bo[Index & 1], 0x40000000 + Index);
        printf("bad program %s:\n  %lu restarts, %I64d ms, error %lu, interrupts %lx, protection %lx; then %lu of 100 commands  %s\n", Name[Kind], Q.Restarts - Before,
               (End.QuadPart - Start.QuadPart) * 1000 / Frequency.QuadPart, Bad, Q.Restarts != Before ? Q.HangInterrupts : 0, Q.Restarts != Before ? Q.HangProtection : 0, Index, Good ? "OK" : "FAILED");
        All &= Good;
        if (!Good) break;
    }
    Call(Device[1], IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q));
    printf("restarts: %lu in all, %lu blamed on the other program  %s\n", Q.Restarts, Q.ClientRestarts, All && !Q.ClientRestarts ? "OK" : "FAILED");
    return All;
}

int main(void)
{
    HANDLE Device[2];
    QCOM_ADRENO_BO Bo[2], Shared = { 0 };
    LARGE_INTEGER Start, End, Frequency;
    ULONG Index, Close;
    int Good = 1;

    for (Index = 0; Index < 2; ++Index)
    {
        Device[Index] = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (Device[Index] == INVALID_HANDLE_VALUE) { printf("the driver is not there: %lu\n", GetLastError()); goto Done; }
    }
    if (!Query(Device[0])) goto Done;
    for (Index = 0; Index < 2; ++Index)
    {
        ZeroMemory(&Bo[Index], sizeof(Bo[Index]));
        Bo[Index].Size = 8192;
        if (!Call(Device[Index], IOCTL_QCOM_ADRENO_BO_CREATE, &Bo[Index], sizeof(Bo[Index]), sizeof(Bo[Index]))) { printf("buffer failed: %lu\n", GetLastError()); goto Done; }
        printf("buffer %lu: GPU %08lx CPU %I64x\n", Index, (ULONG)Bo[Index].GpuAddress, Bo[Index].CpuAddress);
    }
    QueryPerformanceFrequency(&Frequency);
    QueryPerformanceCounter(&Start);
    for (Index = 0; Index < 2000 && Good; ++Index)
        Good = Write(Device[0], &Bo[0], 0x10000000 + Index);
    QueryPerformanceCounter(&End);
    printf("one program:  %lu of 2000 commands, %I64d us each  %s\n", Index, (End.QuadPart - Start.QuadPart) * 1000000 / Frequency.QuadPart / Index, Good ? "OK" : "FAILED");
    for (Index = 0; Index < 1000 && Good; ++Index)
        Good = Write(Device[Index & 1], &Bo[Index & 1], 0x20000000 + Index);
    printf("two programs: %lu of 1000 commands  %s\n", Index, Good ? "OK" : "FAILED");
    Shared.Size = 8192;
    Shared.Flags = QCOM_ADRENO_BO_COHERENT;
    if (!Good) ;
    else if (!Call(Device[0], IOCTL_QCOM_ADRENO_BO_CREATE, &Shared, sizeof(Shared), sizeof(Shared)))
        printf("shared cache: not offered (%lu)\n", GetLastError());
    else
    {
        for (Index = 0; Index < 2000 && Good; ++Index)
            Good = Write(Device[0], &Shared, 0x30000000 + Index);
        printf("shared cache: %lu of 2000 commands  %s\n", Index, Good ? "OK" : "FAILED");
        Call(Device[0], IOCTL_QCOM_ADRENO_BO_CLOSE, &Shared.Handle, sizeof(Shared.Handle), 0);
    }
    if (Good) Misbehave(Device, Bo);
    for (Index = 0; Index < 2; ++Index)
    {
        Close = Bo[Index].Handle;
        printf("close buffer: %s\n", Call(Device[Index], IOCTL_QCOM_ADRENO_BO_CLOSE, &Close, sizeof(Close), 0) ? "OK" : "FAILED");
    }
    Query(Device[0]);
Done:
    if (!getenv("NOPAUSE")) system("pause");
    return 0;
}
