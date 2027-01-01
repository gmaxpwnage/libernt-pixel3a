/* Checks that the GPU is switched off when nothing uses it, comes back with the next work, and its time goes on */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <libernt/drivers/qcomadreno.h>

#define PAGE    4096

static HANDLE Device;
static int Bad;

static void Result(const char *What, int Good, ULONG64 Detail)
{
    printf("%-60s %s (%I64u)\n", What, Good ? "OK" : "FAILED", Detail);
    Bad += !Good;
}

static BOOL Call(DWORD Code, void *Buffer, DWORD In, DWORD Out)
{
    DWORD Done;
    return DeviceIoControl(Device, Code, Buffer, In, Buffer, Out, &Done, NULL);
}

static ULONG Odd(ULONG Value) { Value ^= Value >> 16; Value ^= Value >> 8; Value ^= Value >> 4; return (~0x6996UL >> (Value & 15)) & 1; }
static ULONG Packet(ULONG Opcode, ULONG Count) { return 0x70000000 | Count | Odd(Count) << 15 | Opcode << 16 | Odd(Opcode) << 23; }

static QCOM_ADRENO_QUERY Ask(void)
{
    QCOM_ADRENO_QUERY Q = { 0 };
    if (!Call(IOCTL_QCOM_ADRENO_QUERY, &Q, 0, sizeof(Q))) Q.State = 999;
    return Q;
}

static LONGLONG Now(void) { LARGE_INTEGER T; QueryPerformanceCounter(&T); return T.QuadPart; }

int main(int argc, char **argv)
{
    ULONG Rounds = argc > 1 ? atoi(argv[1]) : 20, Round, Index, Seen = 0, Wrong = 0, Slowest = 0, Sum = 0, Fastest = ~0UL, Jumps = 0, Extra = 0;
    QCOM_ADRENO_BO Own = { .Size = 4 * PAGE };
    volatile ULONG *Memory, *c;
    QCOM_ADRENO_QUERY First, Q, Before;
    LARGE_INTEGER Frequency;
    LONGLONG Start, At = 0;

    QueryPerformanceFrequency(&Frequency);
    Device = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (Device == INVALID_HANDLE_VALUE) { printf("no GPU: %lu\n", GetLastError()); return 1; }
    for (Index = 0; Index < 100 && Ask().State != QcomAdrenoReady; ++Index) Sleep(100);
    /* The blinking caret of a console is work for the GPU */
    ShowWindow(GetConsoleWindow(), SW_MINIMIZE);
    First = Before = Ask();
    printf("state %lu, %lu Hz, %lu sleeps, %lu restarts\n", First.State, First.CurrentFrequency, First.Sleeps, First.Restarts);
    Result("a buffer", Call(IOCTL_QCOM_ADRENO_BO_CREATE, &Own, sizeof(Own), sizeof(Own)), GetLastError());
    Memory = (volatile ULONG *)(ULONG_PTR)Own.CpuAddress;
    if (!Memory) return 1;
    c = Memory;
    for (Round = 0; Round < Rounds; ++Round)
    {
        QCOM_ADRENO_SUBMIT S = { .Count = 1, .Command = { { Own.GpuAddress, 6, 0 } } };
        QCOM_ADRENO_WAIT W = { 0, 3000 };
        ULONG Took;

        /* Until it is off, or for a while if something else keeps it busy */
        for (Index = 0; Index < 40; ++Index)
        {
            Q = Ask();
            /* 19.2 MHz */
            if (At)
            {
                double Expected = (double)(Now() - At) * 19200000 / Frequency.QuadPart, Real = (double)(LONGLONG)(Q.Timestamp - Before.Timestamp);
                if (Real < Expected - 40000 || Real > Expected + 40000)
                {
                    if (++Jumps < 6) printf("time went on by %.0f instead of %.0f ticks, %lu Hz before, %lu Hz now\n", Real, Expected, Before.CurrentFrequency, Q.CurrentFrequency);
                }
            }
            Before = Q; At = Now();
            if (!Q.CurrentFrequency) break;
            Sleep(50);
        }
        Seen += !Q.CurrentFrequency;
        Memory[PAGE / 4] = 0x1000 + Round; Memory[2 * PAGE / 4] = 0;
        c[0] = Packet(0x73, 5); c[1] = 0; c[2] = (ULONG)(Own.GpuAddress + 2 * PAGE); c[3] = (ULONG)((Own.GpuAddress + 2 * PAGE) >> 32);
        c[4] = (ULONG)(Own.GpuAddress + PAGE); c[5] = (ULONG)((Own.GpuAddress + PAGE) >> 32);
        Start = Now();
        if (!Call(IOCTL_QCOM_ADRENO_SUBMIT, &S, sizeof(S), sizeof(S))) { Result("work is taken", 0, GetLastError()); break; }
        W.Fence = S.Fence;
        if (!Call(IOCTL_QCOM_ADRENO_WAIT, &W, sizeof(W), 0)) { Result("work gets done", 0, GetLastError()); break; }
        Took = (ULONG)((Now() - Start) * 1000000 / Frequency.QuadPart);
        Wrong += Memory[2 * PAGE / 4] != 0x1000 + Round;
        /* gpusleep ROUNDS MILLISECONDS: work of changing length after each start, so the clock goes up and down */
        if (argc > 2)
        {
            LONGLONG Stop = Now() + (Round % 4) * atoi(argv[2]) * Frequency.QuadPart / 1000;
            while (Now() < Stop)
            {
                if (!Call(IOCTL_QCOM_ADRENO_SUBMIT, &S, sizeof(S), sizeof(S))) { ++Wrong; break; }
                W.Fence = S.Fence;
                if (!Call(IOCTL_QCOM_ADRENO_WAIT, &W, sizeof(W), 0)) { ++Wrong; break; }
                ++Extra;
            }
        }
        if (!Q.CurrentFrequency) { Sum += Took; if (Took > Slowest) Slowest = Took; if (Took < Fastest) Fastest = Took; }
    }
    Q = Ask();
    Result("all rounds done", Round == Rounds, Round);
    Result("the GPU was off before most of them", Seen * 2 > Rounds, Seen);
    Result("every answer was right", !Wrong, Wrong);
    Result("its time goes on", !Jumps, Jumps);
    Result("no restarts", Q.Restarts == First.Restarts, Q.Restarts);
    ShowWindow(GetConsoleWindow(), SW_RESTORE);
    if (Seen) printf("from off to the answer: %lu us at best, %lu on average, %lu at worst; %lu sleeps in all\n", Fastest, Sum / Seen, Slowest, Q.Sleeps);
    printf("%lu more pieces of work\n%d failures\n", Extra, Bad);
    fflush(NULL);
    return Bad;
}
