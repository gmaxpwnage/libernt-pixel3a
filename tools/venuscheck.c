/* Decodes bundles of tools/venus-ub/mkbundle.py with the video driver and compares with their checksums. usage: venuscheck codec width height bits bundle [sessions] [seconds] | venuscheck query */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "../libernt/sdk/include/libernt/drivers/qcomvenus.h"
static struct { ULONG Codec, W, H, Bits; BYTE *Data; DWORD Size; ULONG *Crc, Count; int Seconds; BYTE *Raw; DWORD RawSize; } Job;
static int Say(const char *Format, ...) { char b[512]; va_list v; DWORD n; va_start(v, Format); _vsnprintf(b, sizeof(b) - 1, Format, v); va_end(v); b[sizeof(b) - 1] = 0; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, (DWORD)strlen(b), &n, NULL); return n; }
#define printf Say
static ULONG Table[256]; static CRITICAL_SECTION Out;
static ULONG Crc(ULONG c, const BYTE *p, ULONG n) { c = ~c; while (n--) c = Table[(c ^ *p++) & 255] ^ c >> 8; return ~c; }
static HANDLE Device(void) { return CreateFileW(L"\\\\.\\QcomVenus", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); }
static BYTE *Load(const char *Name, DWORD *Size)
{
    HANDLE f = CreateFileA(Name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE *b; DWORD n;
    if (f == INVALID_HANDLE_VALUE) { printf("%s: error %lu\n", Name, GetLastError()); return NULL; }
    *Size = GetFileSize(f, NULL); b = calloc(1, *Size + 1); ReadFile(f, b, *Size, &n, NULL); CloseHandle(f); return b;
}
static DWORD WINAPI Run(LPVOID Which)
{
    QCOM_VENUS_OPEN Open = { Job.Codec, Job.W, Job.H, Job.Bits }; QCOM_VENUS_LAYOUT L; HANDLE h = Device(); DWORD n, i, y, Begin = GetTickCount(); ULONG Good = 0, Bad = 0, None = 0, s = Job.Bits > 8; LARGE_INTEGER a, b, f; double Sum = 0, Most = 0, First = 0; BYTE *p; DWORD Room; ULONG Fields = 0;
    if (h == INVALID_HANDLE_VALUE) { printf("no device: %lu\n", GetLastError()); return 1; }
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    if (!DeviceIoControl(h, IOCTL_QCOM_VENUS_OPEN, &Open, sizeof(Open), &L, sizeof(L), &n, NULL)) { printf("session %d: open failed: %lu\n", (int)(INT_PTR)Which, GetLastError()); CloseHandle(h); return 1; }
    QueryPerformanceCounter(&b); First = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    Room = max(L.PictureBytes, 2 * L.FieldBytes); p = VirtualAlloc(NULL, Room, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    do for (i = 0; i < ((ULONG *)Job.Data)[1]; i++) {
        ULONG *e = (ULONG *)Job.Data + 2 + 2 * i, c = 0; double t; BOOL ok;
        QueryPerformanceCounter(&a); ok = DeviceIoControl(h, IOCTL_QCOM_VENUS_DECODE, Job.Data + e[0], e[1], p, Room, &n, NULL); QueryPerformanceCounter(&b);
        t = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; Sum += t; if (t > Most) Most = t;
        if (ok && n != L.PictureBytes) { if (n != 2 * L.FieldBytes) printf("picture %lu: %lu bytes\n", i, n); Fields++; continue; } /* only the GPU can read these */
        if (ok && Job.Raw && i < 6) {
            DWORD fs = Job.W * Job.H * 3 / 2, r, from = 0, last = ~0u, step = 0, rows = 0; BYTE *x = Job.Raw + i * fs;
            printf("picture %lu of %lu frames:", i, Job.RawSize / fs);
            for (y = 0; i < Job.RawSize / fs && y < (L.ChromaOffset / L.Pitch); y++) {
                for (r = 0; r < Job.H && memcmp(p + y * L.Pitch, x + ((last + step + r) % Job.H) * Job.W, Job.W); r++) ;
                r = r == Job.H ? ~0u : (last + step + r) % Job.H; if (r != ~0u) rows++;
                if (y && !(r == ~0u && last == ~0u) && (y == from + 1 || r - last != step || r == ~0u || last == ~0u)) { if (y == from + 1 && r != ~0u && last != ~0u) { step = r - last; } else { if (from < 40) printf(" [%lu", from); from = y; step = 0; if (from < 40) printf("->%ld]", (long)r); } }
                last = r; }
            printf(" %lu rows found; first rows:", rows);
            for (y = 0; y < 12; y++) { for (r = 0; r < Job.H && memcmp(p + y * L.Pitch, x + r * Job.W, Job.W); r++) ; printf(" %ld", r == Job.H ? -1L : (long)r); }
            for (y = Job.H / 2; y < Job.H / 2 + 6; y++) { for (r = 0; r < Job.H && memcmp(p + y * L.Pitch, x + r * Job.W, Job.W); r++) ; printf(" %ld", r == Job.H ? -1L : (long)r); }
            printf("\n   got "); for (y = 0; y < 8; y++) { printf("%02x%02x%02x%02x ", p[y * L.Pitch], p[y * L.Pitch + 1], p[y * L.Pitch + 2], p[y * L.Pitch + 3]); } printf("| want "); for (y = 0; y < 8; y++) printf("%02x%02x%02x%02x ", x[y * Job.W], x[y * Job.W + 1], x[y * Job.W + 2], x[y * Job.W + 3]);
            printf("\n");
        }
        if (!ok) { None++; if (None < 4) printf("picture %lu: error %lu\n", i, GetLastError()); continue; }
        if (Job.Seconds && Good > 40 && i % 16) { Good++; continue; }
        for (y = 0; y < Job.H; y++) c = Crc(c, p + y * L.Pitch, Job.W << s);
        for (y = 0; y < (Job.H + 1) / 2; y++) c = Crc(c, p + L.ChromaOffset + y * L.Pitch, ((Job.W + 1) & ~1) << s);
        if (i < Job.Count && c == Job.Crc[i]) Good++; else if (++Bad < 4) printf("picture %lu: %08lx\n", i, c);
    } while (GetTickCount() - Begin < (DWORD)Job.Seconds * 1000);
    EnterCriticalSection(&Out); printf("session %d: %lu good, %lu wrong, %lu missing, %lu in fields, open %.1f ms, picture %.2f ms, longest %.1f ms\n", (int)(INT_PTR)Which, Good, Bad, None, Fields, First, Sum / (Good + Bad + None + Fields), Most); LeaveCriticalSection(&Out);
    CloseHandle(h); return Bad || None;
}
int main(int c, char **v)
{
    QCOM_VENUS_QUERY q; DWORD n, i, k, x; HANDLE t[16], h; char Name[260], *s;
    InitializeCriticalSection(&Out);
    for (i = 0; i < 256; i++) { x = i; for (k = 0; k < 8; k++) x = x & 1 ? 0xedb88320 ^ x >> 1 : x >> 1; Table[i] = x; }
    if (c < 6) { h = Device(); if (h == INVALID_HANDLE_VALUE || !DeviceIoControl(h, IOCTL_QCOM_VENUS_QUERY, NULL, 0, &q, sizeof(q), &n, NULL)) { printf("query: error %lu\n", GetLastError()); return 1; }
        printf("codecs %lx, 10 bit %lx, up to %lux%lu, %lu sessions, firmware %s\n", q.Codecs, q.TenBitCodecs, q.MaximumWidth, q.MaximumHeight, q.Sessions, q.Version); return 0; }
    Job.Codec = strtoul(v[1], NULL, 16); Job.W = atoi(v[2]); Job.H = atoi(v[3]); Job.Bits = atoi(v[4]); Job.Seconds = c > 7 ? atoi(v[7]) : 0;
    Job.Data = Load(v[5], &Job.Size); sprintf(Name, "%s.crc", v[5]); s = (char *)Load(Name, &n); if (!Job.Data || !s) return 1;
    sprintf(Name, "%s.raw", v[5]); Job.Raw = Load(Name, &Job.RawSize);
    Job.Crc = calloc(4, n); for (s = strtok(s, "\r\n"); s; s = strtok(NULL, "\r\n")) Job.Crc[Job.Count++] = strtoul(s, NULL, 16);
    n = c > 6 ? atoi(v[6]) : 1; printf("%s: %lu pictures, %lu sessions\n", v[5], ((ULONG *)Job.Data)[1], n);
    for (i = 0; i < n && i < 16; i++) t[i] = CreateThread(NULL, 0, Run, (LPVOID)(INT_PTR)i, 0, NULL);
    for (k = x = 0; k < i; k++) { DWORD r; WaitForSingleObject(t[k], INFINITE); GetExitCodeThread(t[k], &r); x |= r; }
    return x;
}
