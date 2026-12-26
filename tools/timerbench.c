/* the display's reported refresh rate, and how exact waits are */
#include <windows.h>
#include <stdio.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif
static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }
static void Run(const char *Name, HANDLE Timer, double Ms)
{
    double Sum = 0, Max = 0; int i;
    for (i = 0; i < 100; ++i)
    {
        LARGE_INTEGER w; double t = Now(); w.QuadPart = -(LONGLONG)(Ms * 10000);
        if (Timer) { SetWaitableTimer(Timer, &w, 0, NULL, NULL, FALSE); WaitForSingleObject(Timer, INFINITE); } else Sleep((DWORD)Ms);
        t = Now() - t; Sum += t; if (t > Max) Max = t;
    }
    printf("%s %.0f ms: %.2f on average, %.2f at most\n", Name, Ms, Sum / 100, Max); fflush(NULL);
}
int main(void)
{
    DEVMODEW m; DISPLAY_DEVICEW d; DWORD i; HANDLE t = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    HDC dc = GetDC(NULL);
    memset(&m, 0, sizeof(m)); m.dmSize = sizeof(m);
    if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &m)) printf("current mode %lux%lu at %lu Hz, VREFRESH %d\n", m.dmPelsWidth, m.dmPelsHeight, m.dmDisplayFrequency, GetDeviceCaps(dc, VREFRESH));
    for (i = 0; i < 20 && EnumDisplaySettingsW(NULL, i, &m); ++i) printf("  mode %lu: %lux%lu %lu bits %lu Hz\n", i, m.dmPelsWidth, m.dmPelsHeight, m.dmBitsPerPel, m.dmDisplayFrequency);
    for (i = 0; d.cb = sizeof(d), EnumDisplayDevicesW(NULL, i, &d, 0); ++i) printf("  display %lu: %ls, flags %lx\n", i, d.DeviceString, d.StateFlags);
    printf("fine timer %p, error %lu\n", t, GetLastError());
    Run("fine timer", t, 1); Run("fine timer", t, 8); Run("sleep", NULL, 1); Run("sleep", NULL, 8);
    system("pause"); return 0;
}
