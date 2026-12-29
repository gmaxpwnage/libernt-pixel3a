/* Presses the buttons of the running Camera app and watches its picture. usage: camclick off|on|auto[@percent] ...  (one photo for each), focus[=N], tap=X,Y (percent of the picture area) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int Bad;
static HWND Window, Flash, Photo;
static DWORD *Pixels;
/* The mean of the picture above the buttons */
static int Level(HDC m)
{
    RECT c; HDC d = GetDC(Window); int i, s = 0;
    GetClientRect(Window, &c); StretchBlt(m, 0, 0, 64, 64, d, c.right * 3 / 8, c.bottom / 4, c.right / 4, c.bottom / 4, SRCCOPY); ReleaseDC(Window, d); GdiFlush();
    for (i = 0; i < 64 * 64; i++) s += (Pixels[i] & 255) + (Pixels[i] >> 7 & 510) + (Pixels[i] >> 16 & 255);
    return s / (4 * 64 * 64);
}
static int Files(const char *folder, char *last, DWORD *size)
{
    char p[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; int n = 0; FILETIME t = { 0, 0 };
    sprintf(p, "%s\\*.jpg", folder); h = FindFirstFileA(p, &f); if (h == INVALID_HANDLE_VALUE) return 0;
    do { n++; if (CompareFileTime(&f.ftLastWriteTime, &t) >= 0) { t = f.ftLastWriteTime; strcpy(last, f.cFileName); *size = f.nFileSizeLow; } } while (FindNextFileA(h, &f)); FindClose(h); return n;
}
int main(int c, char **v)
{
    static const char *Modes[] = { "off", "on", "auto" }; char folder[MAX_PATH], text[100], title[200], last[MAX_PATH] = ""; BITMAPINFO b; HDC m; HBITMAP h; int i, k; DWORD size = 0;

    for (i = 0; i < 80 && (!(Window = FindWindowA("LiberNTCamera", NULL)) || !(Photo = GetDlgItem(Window, 3001)) || !IsWindowEnabled(Photo)); i++) Sleep(100);
    if (!Photo || !IsWindowEnabled(Photo)) { printf("FAIL: no camera app with an enabled photo button\n"); return 1; }
    Flash = GetDlgItem(Window, 3000); printf("ready after %d ms, flash button %s\n", i * 100, IsWindowVisible(Flash) ? "visible" : "hidden"); Sleep(1500);
    ZeroMemory(&b, sizeof(b)); b.bmiHeader.biSize = sizeof(b.bmiHeader); b.bmiHeader.biWidth = b.bmiHeader.biHeight = 64; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32;
    m = CreateCompatibleDC(NULL); h = CreateDIBSection(m, &b, DIB_RGB_COLORS, (void **)&Pixels, NULL, 0); SelectObject(m, h);
    { HRESULT (WINAPI *Folder)(HWND, int, HANDLE, DWORD, LPSTR) = (void *)GetProcAddress(LoadLibraryA("shell32.dll"), "SHGetFolderPathA"); if (!Folder || Folder(NULL, 0x27, NULL, 0, folder)) { printf("FAIL: no pictures folder\n"); return 1; } strcat(folder, "\\Camera Roll"); printf("photos in %s (profile %s)\n", folder, getenv("USERPROFILE")); }
    for (k = 1; k < c; k++)
    {
        int Before = Files(folder, last, &size), After, Low = 999, High = 0, Rest, Took = -1, White = -1, Gone = -1; DWORD t; char want[16], *At = strchr(v[k], '@'); int Power = At ? atoi(At + 1) : -1; if (At) *At = 0;
        if (!strncmp(v[k], "tap=", 4)) {
            int x = 0, y = 0, p = -1, q, Top; HWND s = GetDlgItem(Window, 3004), b = GetDlgItem(Window, 3005); RECT c, w; POINT o = { 0, 0 }; COLORREF e = 1, g; HDC d; sscanf(v[k] + 4, "%d,%d", &x, &y); int seen = 0, i, wide, lost = 0; if (!IsZoomed(Window)) { ShowWindow(Window, SW_MAXIMIZE); Sleep(1500); }
            GetClientRect(Window, &c); GetWindowRect(b, &w); ClientToScreen(Window, &o); Top = w.top - o.y; x = c.right * x / 100; y = Top * y / 100;
            printf("%s: at %d,%d of %ldx%d:", v[k], x, y, c.right, Top); SendMessageA(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)); SendMessageA(Window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
            /* The left side of the marker is somewhere left of the tap; e: 1 white, 2 green, 3 red */
            wide = c.right / 5; e = 9;
            for (t = GetTickCount(); GetTickCount() - t < 5000; Sleep(15)) {
                d = GetDC(Window); StretchBlt(m, 0, 0, 64, 1, d, x - 64, y, 64, 1, SRCCOPY); StretchBlt(m, 0, 1, 64, 1, d, x - 128, y, 64, 1, SRCCOPY); ReleaseDC(Window, d); GdiFlush(); g = 0;
                for (i = 62 * 64; i < 64 * 64; i++) { COLORREF q = Pixels[i] & 0xFFFFFF; if (q == 0x00C850) g = 2; else if (q == 0xE62828) g = 3; else if (q == 0xFFFFFF && !g) g = 1; }
                if (!g && (seen & 14) && !(seen & 12)) lost++; if (g != e) printf(" [%s at %lu ms]", g == 1 ? "white" : g == 2 ? "green" : g ? "red" : "no marker", GetTickCount() - t); e = g; seen |= 1 << g; q = (int)SendMessageA(s, WM_USER, 0, 0); if (q != p) printf(" %d", q); p = q; }
            printf(" (window %s, marker about %d wide)", IsZoomed(Window) ? "maximised" : "small", wide); if (lost) printf(" gone %d times while searching", lost); if (!(seen & 2) || !(seen & 12) || e > 1 || lost) { printf("FAIL: marker\n"); Bad++; }
            SendMessageA(b, WM_GETTEXT, sizeof(text), (LPARAM)text); printf(" '%s'\n", text); if (!strstr(text, "point")) { printf("FAIL: tap\n"); Bad++; } fflush(NULL);
            continue;
        }
        if (!strncmp(v[k], "focus", 5)) {
            HWND s = GetDlgItem(Window, 3004), b = GetDlgItem(Window, 3005); int Hand = v[k][5] == '=' ? atoi(v[k] + 6) : -1, p = -1, q;
            printf("%s: slider %s, range %d to %d, at %d:", v[k], IsWindowVisible(s) ? "visible" : "hidden", (int)SendMessageA(s, WM_USER + 1, 0, 0), (int)SendMessageA(s, WM_USER + 2, 0, 0), (int)SendMessageA(s, WM_USER, 0, 0));
            if (Hand >= 0) { SendMessageA(s, WM_USER + 5, TRUE, Hand); SendMessageA(Window, WM_HSCROLL, 8, (LPARAM)s); } else SendMessageA(b, BM_CLICK, 0, 0);
            for (t = GetTickCount(); GetTickCount() - t < (Hand >= 0 ? 700u : 3500u); Sleep(20)) { q = (int)SendMessageA(s, WM_USER, 0, 0); if (q != p) printf(" %d", q); p = q; }
            SendMessageA(b, WM_GETTEXT, sizeof(text), (LPARAM)text); printf(" '%s'\n", text);
            if (!IsWindowVisible(s) || !IsWindowVisible(b) || (Hand >= 0 && (p != Hand || !strstr(text, "manual")))) { printf("FAIL: focus\n"); Bad++; }
            continue;
        }
        for (i = 0; i < 3 && strcmp(v[k], Modes[i]); i++) ;
        if (i == 3) return 1;
        sprintf(want, ": %s", v[k]);
        for (i = 0; i < 4 && IsWindowVisible(Flash); i++) { SendMessageA(Flash, WM_GETTEXT, sizeof(text), (LPARAM)text); if (strstr(text, want)) break; SendMessageA(Flash, BM_CLICK, 0, 0); }
        if (Power >= 0)
        {
            HWND s = GetDlgItem(Window, 3002); SendMessageA(s, WM_USER + 5, TRUE, Power); SendMessageA(Window, WM_HSCROLL, 8, (LPARAM)s); SendMessageA(GetDlgItem(Window, 3003), WM_GETTEXT, sizeof(title), (LPARAM)title); printf("slider %s, %s, '%s'\n", IsWindowVisible(s) ? "visible" : "hidden", IsWindowEnabled(s) ? "enabled" : "disabled", title); sprintf(want, ": %d%%", Power); if (!IsWindowVisible(s) || !strstr(title, want)) { printf("FAIL: slider\n"); Bad++; }
        }
        Rest = Level(m); printf("%s (%s): level %d:", v[k], IsWindowVisible(Flash) ? text : "no flash", Rest); SendMessageA(Photo, BM_CLICK, 0, 0); t = GetTickCount();
        while (GetTickCount() - t < 2500) {
            { HWND w = FindWindowA("LiberNTCameraLight", NULL); BOOL on = w && IsWindowVisible(w); if (on && White < 0) { HDC d = GetDC(NULL); int x = GetSystemMetrics(SM_CXSCREEN), y = GetSystemMetrics(SM_CYSCREEN); RECT q; White = GetTickCount() - t; GetWindowRect(w, &q); printf(" [white %ldx%ld at %d ms, pixels %06lx %06lx %06lx]", q.right - q.left, q.bottom - q.top, White, GetPixel(d, 2, 2), GetPixel(d, x / 2, y / 2), GetPixel(d, x - 3, y - 3)); ReleaseDC(NULL, d); } if (!on && White >= 0 && Gone < 0) { Gone = GetTickCount() - t; printf(" [gone at %d ms]", Gone); } } int l = Level(m); printf(" %d", l); if (l < Low) Low = l; if (l > High) High = l; if (Took < 0 && IsWindowEnabled(Photo)) Took = GetTickCount() - t; Sleep(40); }
        After = Files(folder, last, &size); GetWindowTextA(Window, title, sizeof(title));
        printf("\n  lowest %d, highest %d, ready again after %d ms, %d new file, %s, %lu bytes, title '%s'\n", Low, High, Took, After - Before, last, size, title);
        { char p[2 * MAX_PATH]; BYTE x[4] = { 0 }; FILE *f; sprintf(p, "%s\\%s", folder, last); f = fopen(p, "rb"); if (f) { fread(x, 1, 2, f); fseek(f, -2, SEEK_END); fread(x + 2, 1, 2, f); fclose(f); } if (x[0] != 0xFF || x[1] != 0xD8 || x[2] != 0xFF || x[3] != 0xD9) { printf("FAIL: not a whole JPEG file\n"); Bad++; } }
        if (After != Before + 1 || !size || Took < 0) { printf("FAIL: no photo\n"); Bad++; } fflush(NULL);
    }
    printf("camclick: %d failures\n", Bad); return Bad != 0;
}
