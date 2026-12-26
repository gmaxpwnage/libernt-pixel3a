/* how long it takes until a program can read its own drawing back from the screen, and whether the colour is right. usage: screenread [rounds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return 1000.0 * t.QuadPart / f.QuadPart; }
static void Pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } }
int main(int argc, char **argv)
{
    HRESULT (WINAPI *Flush)(void) = (void *)GetProcAddress(LoadLibraryA("dwmapi.dll"), "DwmFlush");
    int Rounds = argc > 1 ? atoi(argv[1]) : 20, i, x, y, Right = 0, Bits = 0; double t, a, Sum = 0, Most = 0, Start = Now(); HWND w; HDC d, s, m; HBITMAP b; COLORREF First = 0, Want = 0; RECT r = { 0, 0, 200, 200 };
    w = CreateWindowExA(WS_EX_TOPMOST, "static", "screenread", WS_POPUP | WS_VISIBLE, 500, 1200, 200, 200, NULL, NULL, NULL, NULL); Pump(); d = GetDC(w); s = GetDC(NULL);
    for (i = 0; i < Rounds && Now() - Start < 20000; ++i)
    {
        COLORREF c = RGB(40 + i * 7 % 200, 250 - i * 11 % 200, i * 37 % 256), p; HBRUSH h = CreateSolidBrush(c);
        FillRect(d, &r, h); DeleteObject(h); GdiFlush(); t = Now(); p = GetPixel(s, 600, 1300); a = Now() - t; Sum += a; if (a > Most) Most = a;
        if (p == c) ++Right; else { First = p; Want = c; } Pump();
    }
    printf("one pixel: %d of %d right, %.2f ms each, longest %.1f ms", Right, i, Sum / i, Most); if (Right < i) printf("; last wrong one 0x%06lx, expected 0x%06lx", First, Want); printf("\n");
    m = CreateCompatibleDC(s); b = CreateCompatibleBitmap(s, 200, 200); SelectObject(m, b); t = Now(); BitBlt(m, 0, 0, 200, 200, s, 500, 1200, SRCCOPY); a = Now() - t;
    for (y = 0; y < 200; y += 20) for (x = 0; x < 200; x += 20) Bits += GetPixel(m, x, y) == GetPixel(d, x, y); printf("block: %d of 100 pixels right, %.2f ms\n", Bits, a);
    if (Flush) { for (Sum = Most = 0, i = 0, Start = Now(); i < Rounds && Now() - Start < 10000; ++i) { HBRUSH h = CreateSolidBrush(RGB(i, i, i)); FillRect(d, &r, h); DeleteObject(h); t = Now(); Flush(); a = Now() - t; Sum += a; if (a > Most) Most = a; } printf("DwmFlush: %d times, %.2f ms each, longest %.1f ms\n", i, Sum / i, Most); }
    fflush(NULL); ReleaseDC(NULL, s); DestroyWindow(w); return 0;
}
