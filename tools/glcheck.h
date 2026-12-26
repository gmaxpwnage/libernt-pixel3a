/* lets the in-tree gears test print to a console on the phone, then shows the GPU's own report. */
#include <stdio.h>
#include <stdlib.h>
#include <winioctl.h>
#include <libernt/drivers/qcomadreno.h>
static int Good, Bad;
#define ok(c, ...) do { if (c) ++Good; else { ++Bad; printf("FAILED: "); printf(__VA_ARGS__); fflush(NULL); } } while (0)
#define trace(...) do { printf(__VA_ARGS__); fflush(NULL); } while (0)
#define skip(...) printf(__VA_ARGS__)
static void Report(void)
{
    QCOM_ADRENO_QUERY Q; DWORD n; WCHAR Name[64]; DWORD Size = sizeof(Name);
    HANDLE d = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\RenderNode", L"OpenGLDriverName", RRF_RT_REG_SZ, NULL, Name, &Size)) wcscpy(Name, L"none");
    printf("GPU library: %ls\n", Name);
    if (d == INVALID_HANDLE_VALUE || !DeviceIoControl(d, IOCTL_QCOM_ADRENO_QUERY, NULL, 0, &Q, sizeof(Q), &n, NULL)) { printf("no GPU driver: %lu\n", GetLastError()); return; }
    CloseHandle(d);
    printf("GPU state %lu start %lx fence %lu of %lu faults %lu restarts %lu\n", Q.State, Q.StartStatus, Q.Completed, Q.Submitted, Q.Faults, Q.Restarts);
    if (Q.Faults || Q.HangInterrupts) printf("fault %lx at %I64x, hang %lx after fence %lu in %I64x, %lx left\n",
        Q.FaultStatus, Q.FaultAddress, Q.HangInterrupts, Q.HangFence, Q.HangCommands, Q.HangCommandsLeft);
    fflush(NULL);
}
static LONG Checks;
static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }
static void DrawScene(float angle);
static void Split(HDC dc, int width, int height)
{
    BITMAPINFO b = { { sizeof(b.bmiHeader), width, -height, 1, 32, BI_RGB } };
    void *Bits = malloc(width * height * 4);
    double t[4]; int i;
    if (!Bits) return;
    glFinish(); t[0] = Now();
    for (i = 0; i < 10; ++i) { DrawScene(i * 3.0f); glFinish(); }
    t[1] = Now();
    for (i = 0; i < 10; ++i) glReadPixels(0, 0, width, height, 0x80E1, GL_UNSIGNED_BYTE, Bits);
    t[2] = Now();
    for (i = 0; i < 10; ++i) SetDIBitsToDevice(dc, 0, 0, width, height, 0, 0, 0, height, Bits, &b, DIB_RGB_COLORS);
    t[3] = Now();
    printf("  failed checks so far %ld\n", Checks);
    printf("  one frame: draw %.1f ms, read back %.1f ms, show %.1f ms\n", (t[1] - t[0]) / 10, (t[2] - t[1]) / 10, (t[3] - t[2]) / 10); fflush(NULL);
    free(Bits);
}
typedef PRUNTIME_FUNCTION (NTAPI *LOOKUP)(DWORD64, PDWORD64, PVOID);
typedef PVOID (NTAPI *UNWIND)(DWORD, DWORD64, DWORD64, PRUNTIME_FUNCTION, PCONTEXT, PVOID *, PDWORD64, PVOID);
static void Where(DWORD64 Pc)
{
    HMODULE m = NULL; WCHAR Path[MAX_PATH] = L"?"; WCHAR *n;
    if (GetModuleHandleExW(6, (LPCWSTR)Pc, &m)) GetModuleFileNameW(m, Path, MAX_PATH);
    n = wcsrchr(Path, L'\\');
    printf(" %.12ls+%I64x", n ? n + 1 : Path, Pc - (DWORD64)m);
}
static void Stack(PEXCEPTION_POINTERS e, int Depth)
{
    HMODULE Nt = GetModuleHandleW(L"ntdll.dll");
    LOOKUP Lookup = (LOOKUP)GetProcAddress(Nt, "RtlLookupFunctionEntry");
    UNWIND Unwind = (UNWIND)GetProcAddress(Nt, "RtlVirtualUnwind");
    CONTEXT c = *e->ContextRecord; int i;
    for (i = 0; i < Depth && c.Pc; ++i)
    {
        DWORD64 Base = 0, Frame, Pc = c.Pc; PVOID Data; PRUNTIME_FUNCTION f;
        Where(Pc);
        if (i % 3 == 2) printf("\n");
        fflush(NULL);
        f = Lookup(i ? Pc - 4 : Pc, &Base, NULL);
        if (f) Unwind(0, Base, i ? Pc - 4 : Pc, f, &c, &Data, &Frame, NULL);
        else if (i) break;
        else c.Pc = c.Lr;
    }
    printf("\n"); fflush(NULL);
}
static LONG WINAPI Crash(PEXCEPTION_POINTERS e)
{
    PEXCEPTION_RECORD x = e->ExceptionRecord;
    printf("CRASH %lx, access %I64x to %I64x, thread %lu\n", x->ExceptionCode, (DWORD64)x->ExceptionInformation[0],
           (DWORD64)x->ExceptionInformation[1], GetCurrentThreadId());
    Stack(e, 16); Report(); if (!getenv("NOPAUSE")) system("pause");
    ExitProcess(1);
}
/* Mesa's failed assertions arrive as debug output: the first of each kind is shown with its callers, the rest are counted */
static LONG CALLBACK DebugText(PEXCEPTION_POINTERS e)
{
    static char Seen[3][64]; static LONG Busy;
    const char *Text = (const char *)e->ExceptionRecord->ExceptionInformation[1]; int i;
    if (e->ExceptionRecord->ExceptionCode != 0x40010006 || strncmp(Text, "Mesa: assertion", 15)) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedIncrement(&Checks);
    if (InterlockedExchange(&Busy, 1)) return EXCEPTION_CONTINUE_EXECUTION;
    for (i = 0; i < 3 && Seen[i][0] && strncmp(Seen[i], Text + 24, 63); ++i) ;
    if (i < 3 && !Seen[i][0]) { strncpy(Seen[i], Text + 24, 63); printf("CHECK %.63s thread %lu\n", Text + 24, GetCurrentThreadId()); Stack(e, 21); }
    InterlockedExchange(&Busy, 0);
    return EXCEPTION_CONTINUE_EXECUTION;
}
#define START_TEST(name) static void name(void); \
int main(void) { AddVectoredExceptionHandler(1, DebugText); SetUnhandledExceptionFilter(Crash); if (!getenv("NOPAUSE")) { printf("OpenGL check starts in 15 seconds\n"); fflush(NULL); Sleep(15000); } Report(); name(); \
printf("%d checks passed, %d failed\n", Good, Bad); Report(); if (!getenv("NOPAUSE")) system("pause"); return Bad; } static void name(void)
