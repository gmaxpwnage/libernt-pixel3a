/* Battery use and what keeps the processors awake. usage: sleepcheck watch <seconds> [label] | off | on | sleep | lock | state | devices | disable <service>
   watch: mean current and power of the battery, interrupts, context switches, idle time, and the threads that run most often */
#include <windows.h>
#include <initguid.h>
#include <setupapi.h>
#include <batclass.h>
#include <powrprof.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { USHORT Length, Maximum; PWSTR Buffer; } NAME;
typedef struct { HANDLE Process, Thread; } IDS;
static LONG (NTAPI *Query)(ULONG, PVOID, ULONG, PULONG);
#define PROCESS_INFORMATION_CLASS 5
#define CPU_INFORMATION_CLASS 8
#define THREADS_OFFSET 0x100

typedef struct { LARGE_INTEGER Idle, Kernel, User, Dpc, Interrupt; ULONG Interrupts; } CPU;
typedef struct { LARGE_INTEGER Kernel, User, Create; ULONG Wait; PVOID Start; IDS Id; LONG Priority, Base; ULONG Switches, State, Reason; } THREAD;
typedef struct { ULONG Next, Threads; LARGE_INTEGER R1[3], Create, User, Kernel; NAME Name; LONG Base; HANDLE Pid, Parent; } PROCESS;
typedef struct { HANDLE Pid, Tid; ULONG Switches; ULONGLONG Time; PVOID Start; WCHAR Name[24]; } ROW;

static HANDLE Battery;
static ULONG Tag;

static BOOL OpenBattery(void)
{
    union { SP_DEVICE_INTERFACE_DETAIL_DATA_W Data; BYTE Bytes[1024]; } Detail;
    SP_DEVICE_INTERFACE_DATA Interface = { sizeof(Interface) };
    HDEVINFO Set = SetupDiGetClassDevsW(&GUID_DEVICE_BATTERY, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    DWORD Length, Zero = 0;

    Detail.Data.cbSize = sizeof(Detail.Data);
    if (!SetupDiEnumDeviceInterfaces(Set, NULL, &GUID_DEVICE_BATTERY, 0, &Interface) ||
        !SetupDiGetDeviceInterfaceDetailW(Set, &Interface, &Detail.Data, sizeof(Detail), NULL, NULL))
        return FALSE;
    Battery = CreateFileW(Detail.Data.DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    return Battery != INVALID_HANDLE_VALUE && DeviceIoControl(Battery, IOCTL_BATTERY_QUERY_TAG, &Zero, sizeof(Zero), &Tag, sizeof(Tag), &Length, NULL);
}

static BOOL Status(BATTERY_STATUS *Now)
{
    BATTERY_WAIT_STATUS Wait = { Tag };
    DWORD Length;
    return DeviceIoControl(Battery, IOCTL_BATTERY_QUERY_STATUS, &Wait, sizeof(Wait), Now, sizeof(*Now), &Length, NULL);
}

static ROW *Threads(ULONG *Count)
{
    ULONG Size = 4 << 20, Index, Used = 0;
    BYTE *Buffer = malloc(Size), *At = Buffer;
    ROW *Rows = malloc(4000 * sizeof(ROW));

    *Count = 0;
    if (Query(PROCESS_INFORMATION_CLASS, Buffer, Size, NULL) < 0) return Rows;
    for (;;)
    {
        PROCESS *Process = (PROCESS *)At;
        THREAD *Thread = (THREAD *)(At + THREADS_OFFSET);
        for (Index = 0; Index < Process->Threads && Used < 4000; ++Index, ++Thread, ++Used)
        {
            Rows[Used].Pid = Process->Pid; Rows[Used].Tid = Thread->Id.Thread; Rows[Used].Switches = Thread->Switches;
            Rows[Used].Time = Thread->Kernel.QuadPart + Thread->User.QuadPart; Rows[Used].Start = Thread->Start;
            swprintf(Rows[Used].Name, 24, L"%.20ls", Process->Name.Buffer ? Process->Name.Buffer : L"Idle");
        }
        if (!Process->Next) break;
        At += Process->Next;
    }
    free(Buffer); *Count = Used;
    return Rows;
}

static int BySwitches(const void *A, const void *B)
{
    ULONG X = ((const ROW *)A)->Switches, Y = ((const ROW *)B)->Switches;
    return X < Y ? 1 : X > Y ? -1 : 0;
}

static void Watch(int Seconds, const char *Label)
{
    CPU Before[32], After[32];
    ULONG Cpus, Count0, Count1, I, J, N = 0;
    LONGLONG MilliWatts = 0, MicroAmps = 0; LONG Lowest = -1000000, Highest = 1000000;
    BATTERY_STATUS Now;
    ROW *Rows0, *Rows1;
    ULONGLONG Start;
    double Time;

    Query(CPU_INFORMATION_CLASS, Before, sizeof(Before), &Cpus); Cpus /= sizeof(CPU);
    Rows0 = Threads(&Count0); Start = GetTickCount64();
    while (GetTickCount64() - Start < Seconds * 1000ULL)
    {
        Sleep(2000);
        if (!Status(&Now) || Now.Rate == BATTERY_UNKNOWN_RATE || !Now.Voltage) continue;
        if (GetTickCount64() - Start < 4000) continue; /* the gauge averages */
        MilliWatts += Now.Rate; MicroAmps += (LONGLONG)Now.Rate * 1000000 / Now.Voltage; ++N;
        if (Now.Rate > Lowest) Lowest = Now.Rate;
        if (Now.Rate < Highest) Highest = Now.Rate;
    }
    Time = (GetTickCount64() - Start) / 1000.0;
    Rows1 = Threads(&Count1);
    Query(CPU_INFORMATION_CLASS, After, sizeof(After), &Cpus); Cpus /= sizeof(CPU);
    if (N) printf("## %s: %.1f mA, %.0f mW mean of %lu (%ld to %ld), state %lx, %lu mV\n", Label, MicroAmps / 1000.0 / N, (double)MilliWatts / N, N, Highest, Lowest, Now.PowerState, Now.Voltage);
    else printf("## %s: no battery rate, error %lu\n", Label, GetLastError());
    for (I = 0; I < Cpus; ++I)
        printf("   cpu %lu: %.1f%% idle, %.0f interrupts/s\n", I, (After[I].Idle.QuadPart - Before[I].Idle.QuadPart) / 1e5 / Time, (After[I].Interrupts - Before[I].Interrupts) / Time);
    for (I = 0; I < Count1; ++I)
        for (J = 0; J < Count0; ++J)
            if (Rows0[J].Tid == Rows1[I].Tid && Rows0[J].Pid == Rows1[I].Pid) { Rows1[I].Switches -= Rows0[J].Switches; Rows1[I].Time -= Rows0[J].Time; break; }
    qsort(Rows1, Count1, sizeof(ROW), BySwitches);
    for (I = 0, J = 0; I < Count1 && J < 25; ++I)
        if (Rows1[I].Pid) { printf("   %7.1f/s %6.2f%%  %ls %lu.%lu start %p\n", Rows1[I].Switches / Time, Rows1[I].Time / 1e5 / Time, Rows1[I].Name, HandleToUlong(Rows1[I].Pid), HandleToUlong(Rows1[I].Tid), Rows1[I].Start); ++J; }
    free(Rows0); free(Rows1);
}

/* Turns the devices of a service off, or lists all devices with a service */
static void Devices(const char *Service)
{
    HDEVINFO Set = SetupDiGetClassDevsW(NULL, NULL, NULL, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    SP_DEVINFO_DATA Device = { sizeof(Device) };
    SP_PROPCHANGE_PARAMS Change = { { sizeof(SP_CLASSINSTALL_HEADER), DIF_PROPERTYCHANGE }, DICS_DISABLE, DICS_FLAG_CONFIGSPECIFIC, 0 };
    char Name[100];
    DWORD I;
    for (I = 0; SetupDiEnumDeviceInfo(Set, I, &Device); ++I)
    {
        if (!SetupDiGetDeviceRegistryPropertyA(Set, &Device, SPDRP_SERVICE, NULL, (BYTE *)Name, sizeof(Name), NULL)) continue;
        if (!Service) printf(" %s", Name);
        else if (!_stricmp(Service, Name))
        {
            BOOL Ok = SetupDiSetClassInstallParamsW(Set, &Device, &Change.ClassInstallHeader, sizeof(Change)) && SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, Set, &Device);
            printf("%s: disabled %d, error %lu\n", Name, Ok, Ok ? 0 : GetLastError());
        }
    }
    printf("\n");
}

static void Privilege(void)
{
    HANDLE Token; TOKEN_PRIVILEGES New = { 1 };
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &Token)) return;
    LookupPrivilegeValueW(NULL, L"SeShutdownPrivilege", &New.Privileges[0].Luid);
    New.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    AdjustTokenPrivileges(Token, FALSE, &New, 0, NULL, NULL);
    CloseHandle(Token);
}

int main(int Count, char **Arguments)
{
    const char *What = Count > 1 ? Arguments[1] : "state";
    SYSTEM_POWER_CAPABILITIES Capabilities;
    BATTERY_STATUS Now;

    Query = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation");
    if (!strcmp(What, "watch"))
    {
        if (!OpenBattery()) return printf("FAIL: no battery, error %lu\n", GetLastError()), 1;
        Watch(Count > 2 ? atoi(Arguments[2]) : 30, Count > 3 ? Arguments[3] : "watch");
    }
    else if (!strcmp(What, "off")) SendMessageTimeoutW(GetDesktopWindow(), WM_SYSCOMMAND, SC_MONITORPOWER, 2, SMTO_ABORTIFHUNG, 3000, NULL), printf("display off asked\n");
    else if (!strcmp(What, "on")) printf("display on asked: %lx\n", SetThreadExecutionState(ES_DISPLAY_REQUIRED));
    else if (!strcmp(What, "sleep")) { Privilege(); BOOL Ok = SetSuspendState(FALSE, FALSE, FALSE); printf("%s: sleep asked, error %lu\n", Ok ? "PASS" : "FAIL", Ok ? 0 : GetLastError()); }
    else if (!strcmp(What, "devices")) Devices(NULL);
    else if (!strcmp(What, "disable")) Devices(Arguments[2]);
    else if (!strcmp(What, "lock")) printf("lock: %d\n", LockWorkStation());
    else
    {
        if (GetPwrCapabilities(&Capabilities))
            printf("AoAc %u S1 %u S2 %u S3 %u S4 %u S5 %u, power button %u, batteries %u\n", Capabilities.AoAc, Capabilities.SystemS1, Capabilities.SystemS2, Capabilities.SystemS3,
                   Capabilities.SystemS4, Capabilities.SystemS5, Capabilities.PowerButtonPresent, Capabilities.SystemBatteriesPresent);
        if (OpenBattery() && Status(&Now)) printf("battery: state %lx %lu mWh %lu mV %ld mW\n", Now.PowerState, Now.Capacity, Now.Voltage, (long)Now.Rate);
    }
    fflush(NULL);
    return 0;
}
