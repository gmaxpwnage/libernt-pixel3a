/* Runs the cameras through Media Foundation: names, formats, pace, brightness, and a small picture in the log (ramlog-read.py makes a PNG of it). usage: camtest [seconds] [format] [camera] | camtest both (no pictures) */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <stdio.h>
#include <stdlib.h>
DEFINE_GUID(SourceType, 0xc60ac5fe, 0x252a, 0x478f, 0xa0, 0xef, 0xbc, 0x8f, 0xa5, 0xf7, 0xca, 0xd3);
DEFINE_GUID(SourceVideo, 0x8ac3587a, 0x4ae7, 0x42d8, 0x99, 0xe0, 0x0a, 0x60, 0x13, 0xee, 0xf9, 0x0f);
DEFINE_GUID(SourceName, 0x60d0e559, 0x52f8, 0x4fa2, 0xbb, 0xce, 0xac, 0xdb, 0x34, 0xa8, 0xec, 0x01);
DEFINE_GUID(FrameSize, 0x1652c33d, 0xd6b2, 0x4012, 0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d);
DEFINE_GUID(IidSource, 0x279a808d, 0xaec7, 0x40c8, 0x9c, 0x6b, 0xa6, 0xb4, 0x92, 0xc7, 0x8a, 0x66);
static HRESULT (WINAPI *Start)(ULONG, DWORD);
static HRESULT (WINAPI *Attributes)(IMFAttributes **, UINT32);
static HRESULT (WINAPI *Enumerate)(IMFAttributes *, IMFActivate ***, UINT32 *);
static HRESULT (WINAPI *Reader)(IMFMediaSource *, IMFAttributes *, IMFSourceReader **);
static HRESULT (WINAPI *Initialize)(LPVOID, DWORD);
static IMFActivate **Devices;
static int Limit, Seconds = 3, Format = -1, Only = -1; static BOOL Both;
static CRITICAL_SECTION Out;

static int Clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
/* The same form as the pictures of the screen: count and RGB565, in base64 */
static void Picture(const BYTE *p, int w, int h, const char *name)
{
    static const char Code[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static BYTE b[90000]; int s = (h + 79) / 80, ow = w / s, oh = h / s, n = 0, x, y;

    for (y = 0; y < oh; y++) for (x = 0; x < ow; x++) {
        int l = p[y * s * w + x * s] - 16, c = w * h + y * s / 2 * w + (x * s & ~1), u = p[c] - 128, v = p[c + 1] - 128;
        int r = Clip((298 * l + 409 * v) >> 8), g = Clip((298 * l - 100 * u - 208 * v) >> 8), k = Clip((298 * l + 516 * u) >> 8), q = r >> 3 << 11 | g >> 2 << 5 | k >> 3;
        if (n && b[n - 2] == (q & 255) && b[n - 1] == q >> 8 && b[n - 3] < 255) b[n - 3]++; else if (n + 3 <= (int)sizeof(b)) { b[n++] = 1; b[n++] = q; b[n++] = q >> 8; }
    }
    printf("picture of %s\nSCREEN %dx%d %d\n", name, ow, oh, n);
    for (x = 0; x < n; x += 3) printf("%c%c%c%c%s", Code[b[x] >> 2], Code[(b[x] & 3) << 4 | b[x + 1] >> 4], Code[(b[x + 1] & 15) << 2 | b[x + 2] >> 6], Code[b[x + 2] & 63], x / 3 % 18 == 17 || x + 3 >= n ? "\n" : "");
    fflush(NULL);
}
static DWORD WINAPI Run(LPVOID Which)
{
    IMFActivate *Device = Devices[(INT_PTR)Which]; IMFMediaSource *Source = NULL; IMFSourceReader *Read = NULL; IMFMediaType *Type = NULL;
    WCHAR Name[100] = L"?"; char Text[100]; HRESULT hr; UINT64 Size = 0; int i, Frames = 0, Gaps = 0; DWORD Begin, First = 0; LONGLONG Last = 0, Time;
    BYTE *Keep = NULL; DWORD Kept = 0; unsigned Mean = 0;

    Initialize(NULL, COINIT_MULTITHREADED);
    IMFActivate_GetString(Device, &SourceName, Name, 100, NULL); sprintf(Text, "%ls", Name);
    hr = IMFActivate_ActivateObject(Device, &IidSource, (void **)&Source);
    if (SUCCEEDED(hr)) hr = Reader(Source, NULL, &Read);
    EnterCriticalSection(&Out); printf("%s: open %08lx\n", Text, hr);
    if (FAILED(hr)) { LeaveCriticalSection(&Out); return 1; }
    for (i = 0; !Limit && SUCCEEDED(IMFSourceReader_GetNativeMediaType(Read, 0xfffffffc, i, &Type)); i++) { IMFMediaType_GetUINT64(Type, &FrameSize, &Size); printf("  format %d: %lux%lu\n", i, (ULONG)(Size >> 32), (ULONG)Size); IMFMediaType_Release(Type); }
    LeaveCriticalSection(&Out);
    hr = IMFSourceReader_GetNativeMediaType(Read, 0xfffffffc, Format < 0 ? 2 : Format, &Type);
    if (SUCCEEDED(hr)) { IMFMediaType_GetUINT64(Type, &FrameSize, &Size); hr = IMFSourceReader_SetCurrentMediaType(Read, 0xfffffffc, NULL, Type); }
    Begin = GetTickCount();
    while (SUCCEEDED(hr) && GetTickCount() - Begin < (DWORD)Seconds * 1000) {
        IMFSample *Sample = NULL; IMFMediaBuffer *Buffer = NULL; DWORD Stream, Flags = 0; BYTE *Data;

        hr = IMFSourceReader_ReadSample(Read, 0xfffffffc, 0, &Stream, &Flags, &Time, &Sample);
        if (FAILED(hr) || Flags & 3) { printf("%s: read %08lx, flags %lx\n", Text, hr, Flags); break; }
        if (!Sample) continue;
        if (!Frames++) First = GetTickCount() - Begin; else if (Time - Last > 500000) Gaps++;
        Last = Time;
        if (GetTickCount() - Begin + 400 > (DWORD)Seconds * 1000 && !Keep && SUCCEEDED(IMFSample_ConvertToContiguousBuffer(Sample, &Buffer))) {
            if (SUCCEEDED(IMFMediaBuffer_Lock(Buffer, &Data, NULL, &Kept))) { Keep = malloc(Kept); if (Keep) memcpy(Keep, Data, Kept); IMFMediaBuffer_Unlock(Buffer); }
            IMFMediaBuffer_Release(Buffer);
        }
        IMFSample_Release(Sample);
        if (Limit && Frames == 3) break;
    }
    Begin = GetTickCount() - Begin;
    if (Keep) { ULONG64 Sum = 0; ULONG n = (ULONG)(Size >> 32) * (ULONG)Size; for (ULONG k = 0; k < n; k++) Sum += Keep[k]; Mean = Sum / n; }
    EnterCriticalSection(&Out);
    printf("%s: %lux%lu, %d frames in %lu ms, first after %lu ms, %d gaps, %lu bytes, mean luma %u, result %08lx\n", Text, (ULONG)(Size >> 32), (ULONG)Size, Frames, Begin, First, Gaps, Kept, Mean, hr);
    if (Keep && !Both) Picture(Keep, (int)(Size >> 32), (int)(ULONG)Size, Text);
    LeaveCriticalSection(&Out);
    IMFSourceReader_Release(Read); IMFMediaSource_Shutdown(Source); IMFMediaSource_Release(Source); IMFActivate_ShutdownObject(Device); return 0;
}
int main(int c, char **v)
{
    HMODULE m = LoadLibraryA("mfplat.dll"), f = LoadLibraryA("mf.dll"), r = LoadLibraryA("mfreadwrite.dll"), o = LoadLibraryA("ole32.dll");
    IMFAttributes *a = NULL; UINT32 n = 0, i; HRESULT hr; HANDLE t[8];

    Both = c > 1 && !strcmp(v[1], "both");
    if (c > 1 && !strcmp(v[1], "cycle")) { Limit = 400; Both = TRUE; }

    if (c > 1 && !Both) Seconds = atoi(v[1]);
    if (c > 2) Format = atoi(v[2]);
    if (c > 3) Only = atoi(v[3]);
    InitializeCriticalSection(&Out);
    Start = (void *)GetProcAddress(m, "MFStartup"); Attributes = (void *)GetProcAddress(m, "MFCreateAttributes"); Enumerate = (void *)GetProcAddress(f, "MFEnumDeviceSources");
    Reader = (void *)GetProcAddress(r, "MFCreateSourceReaderFromMediaSource"); Initialize = (void *)GetProcAddress(o, "CoInitializeEx");
    if (!Start || !Attributes || !Enumerate || !Reader || !Initialize) { printf("no Media Foundation\n"); return 1; }
    Initialize(NULL, COINIT_MULTITHREADED); hr = Start(MF_VERSION, 0);
    if (SUCCEEDED(hr)) hr = Attributes(&a, 1);
    if (SUCCEEDED(hr)) hr = IMFAttributes_SetGUID(a, &SourceType, &SourceVideo);
    if (SUCCEEDED(hr)) hr = Enumerate(a, &Devices, &n);
    printf("%u cameras, %08lx\n", n, hr);
    if (Limit) { for (int k = 0; k < 60; k++) for (i = 0; i < n; i++) Run((LPVOID)(INT_PTR)i); return 0; }
    for (i = 0; i < n && i < 8; i++) { if (Both) t[i] = CreateThread(NULL, 0, Run, (LPVOID)(INT_PTR)i, 0, NULL); else if (Only < 0 || Only == (int)i) Run((LPVOID)(INT_PTR)i); }
    if (Both && n) WaitForMultipleObjects(min(n, 8), t, TRUE, 30000);
    return 0;
}
