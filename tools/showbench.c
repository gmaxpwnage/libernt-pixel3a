/* how long putting a picture into a window takes, for a small and a screen-sized window */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }
static void Pump(void) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
static void Run(const char *Name, int cx, int cy, int Method, double Limit)
{
    HWND w = CreateWindowExW(WS_EX_TOPMOST, L"showbench", L"", WS_POPUP | WS_VISIBLE, 0, 0, cx, cy, NULL, NULL, GetModuleHandleW(NULL), NULL);
    BITMAPINFO b = { { sizeof(b.bmiHeader), cx, -cy, 1, 32, BI_RGB } };
    HDC dc = GetDC(w), Mem = CreateCompatibleDC(dc);
    DWORD *Bits; HBITMAP s = CreateDIBSection(dc, &b, DIB_RGB_COLORS, (void **)&Bits, NULL, 0); int i, n = 0; double t, e;
    SelectObject(Mem, s);
    for (i = 0; i < cx * cy; ++i) Bits[i] = i * 77;
    for (i = 0; i < 20; ++i) { Pump(); Sleep(20); }
    t = Now();
    do {
        if (Method) BitBlt(dc, 0, 0, cx, cy, Mem, 0, 0, SRCCOPY);
        else SetDIBitsToDevice(dc, 0, 0, cx, cy, 0, 0, 0, cy, Bits, &b, DIB_RGB_COLORS);
        GdiFlush(); Pump(); ++n; e = Now() - t;
    } while (e < Limit);
    DeleteDC(Mem); DeleteObject(s); ReleaseDC(w, dc); DestroyWindow(w); Pump();
    printf("%s %dx%d: %.2f ms, %.0f MB/s\n", Name, cx, cy, e / n, cx * cy * 4.0 * n / e / 1000); fflush(NULL);
}
int main(int argc, char **argv)
{
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"showbench" };
    int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN); double Long = argc > 1 ? atof(argv[1]) * 1000 : 3000;
    RegisterClassW(&c); printf("starting in 10 seconds\n"); fflush(NULL); Sleep(10000);
    Run("SetDIBitsToDevice", 300, 300, 0, 2000); Run("BitBlt", 300, 300, 1, 2000);
    Run("SetDIBitsToDevice", cx - 1, cy - 1, 0, 2000); Run("BitBlt", cx, cy, 1, 2000);
    Run("SetDIBitsToDevice", cx, cy, 0, Long);
    system("pause"); return 0;
}
