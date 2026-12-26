/* how evenly frames come when each one works a while and then waits for its turn */
#include <windows.h>
#include <stdio.h>
#include <GL/gl.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif
static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }
static void Busy(double Ms) { double e = Now() + Ms; while (Now() < e) ; }
static HANDLE Go[4], Done[4]; static double Work;
static DWORD WINAPI Helper(void *p) { int i = (int)(INT_PTR)p; for (;;) { WaitForSingleObject(Go[i], INFINITE); Busy(Work); SetEvent(Done[i]); } }
static void Pace(const char *Name, HANDLE Timer, double Main, int Helpers, double HelperMs)
{
    double Start = Now(), Due = Start, Waited = 0, Asked = 0, Late = 0, t; int n = 0, i;
    while (Now() - Start < 2000)
    {
        Work = HelperMs;
        for (i = 0; i < Helpers; ++i) SetEvent(Go[i]);
        Busy(Main);
        Due += 1000.0 / 60; t = Now();
        if (t < Due)
        {
            LARGE_INTEGER w; w.QuadPart = -(LONGLONG)((Due - t) * 10000);
            SetWaitableTimer(Timer, &w, 0, NULL, NULL, FALSE); WaitForSingleObject(Timer, INFINITE);
            Asked += Due - t; Waited += Now() - t; if (Now() - Due > Late) Late = Now() - Due;
        }
        else Due = t;
        for (i = 0; i < Helpers; ++i) WaitForSingleObject(Done[i], INFINITE);
        ++n;
    }
    printf("%s: %.1f a second, waited %.2f of %.2f ms, latest %.1f ms late\n", Name, n / 2.0, Waited / n, Asked / n, Late); fflush(NULL);
}
static void Swaps(const char *Name, HDC dc, double Ms, int Interval)
{
    BOOL (WINAPI *SwapInterval)(int) = (void *)wglGetProcAddress("wglSwapIntervalEXT"); double Start, In = 0, Max = 0, t; int n = 0; MSG m;
    if (SwapInterval) SwapInterval(Interval);
    Start = Now();
    while (Now() - Start < 2000)
    {
        glClearColor(n % 60 / 60.0f, 0.3f, 0.5f, 1); glClear(GL_COLOR_BUFFER_BIT); Busy(Ms);
        t = Now(); SwapBuffers(dc); t = Now() - t; In += t; if (t > Max) Max = t;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        ++n;
    }
    printf("%s: %.1f a second, %.2f ms in SwapBuffers, %.1f at most\n", Name, n / 2.0, In / n, Max); fflush(NULL);
}
int main(void)
{
    HANDLE t = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); int i;
    PIXELFORMATDESCRIPTOR p = { sizeof(p), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
    HWND w; HDC dc; HGLRC gl;
    for (i = 0; i < 4; ++i) { Go[i] = CreateEventW(NULL, FALSE, FALSE, NULL); Done[i] = CreateEventW(NULL, FALSE, FALSE, NULL); CloseHandle(CreateThread(NULL, 0, Helper, (void *)(INT_PTR)i, 0, NULL)); }
    printf("starting in 8 seconds\n"); fflush(NULL); Sleep(8000);
    Pace("no work", t, 0, 0, 0); Pace("8 ms of work", t, 8, 0, 0); Pace("4 threads for 8 ms", t, 1, 4, 8); Pace("4 threads for 14 ms", t, 1, 4, 14);
    w = CreateWindowExW(WS_EX_TOPMOST, L"STATIC", L"", WS_POPUP | WS_VISIBLE, 500, 20, 200, 100, NULL, NULL, NULL, NULL);
    dc = GetDC(w); SetPixelFormat(dc, ChoosePixelFormat(dc, &p), &p); gl = wglCreateContext(dc); wglMakeCurrent(dc, gl);
    printf("%s\n", glGetString(GL_RENDERER));
    Swaps("swaps, not paced", dc, 0, 0); Swaps("swaps", dc, 0, 1); Swaps("swaps after 8 ms of work", dc, 8, 1);
    system("pause"); return 0;
}
