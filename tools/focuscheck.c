/* Focus of the first camera that has it: its range, the sharpness of the picture over the whole range, then autofocus. usage: focuscheck */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <strmif.h>
#include <stdio.h>
DEFINE_GUID(SourceType, 0xc60ac5fe, 0x252a, 0x478f, 0xa0, 0xef, 0xbc, 0x8f, 0xa5, 0xf7, 0xca, 0xd3);
DEFINE_GUID(SourceVideo, 0x8ac3587a, 0x4ae7, 0x42d8, 0x99, 0xe0, 0x0a, 0x60, 0x13, 0xee, 0xf9, 0x0f);
DEFINE_GUID(FrameSize, 0x1652c33d, 0xd6b2, 0x4012, 0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d);
DEFINE_GUID(IidSource, 0x279a808d, 0xaec7, 0x40c8, 0x9c, 0x6b, 0xa6, 0xb4, 0x92, 0xc7, 0x8a, 0x66);
DEFINE_GUID(IidControl, 0xc6e13370, 0x30ac, 0x11d0, 0xa1, 0x8c, 0x00, 0xa0, 0xc9, 0x11, 0x89, 0x56);
#define FOCUS 6
#define AUTO 1
#define MANUAL 2
static IMFSourceReader *Read; static IAMCameraControl *Control; static int W, H, Bad;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); Bad++; } } while (0)
/* Differences in the middle of the picture, relative to its brightness, as the driver has them */
static double Frame(void)
{
    IMFSample *s = NULL; IMFMediaBuffer *b = NULL; DWORD st, fl, len; LONGLONG t; BYTE *p; double q = 0, m = 0; int x, y, n = 0;
    while (!s) if (FAILED(IMFSourceReader_ReadSample(Read, 0xfffffffc, 0, &st, &fl, &t, &s)) || fl & 3) { printf("FAIL: no frame\n"); exit(1); }
    if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s, &b)) && SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &len))) {
        for (y = H / 4; y < H * 3 / 4; y += 2) for (x = W / 4; x < W * 3 / 4; x++, n++) { int c = p[y * W + x], r = p[y * W + x + 2] - c, d = p[(y + 2) * W + x] - c; q += r * r + d * d; m += c; }
        IMFMediaBuffer_Unlock(b); }
    if (b) IMFMediaBuffer_Release(b);
    IMFSample_Release(s); m /= n; return q / n / (m * m) * 10000;
}
static double After(int frames) { double v = 0; int i; for (i = 0; i < frames; i++) Frame(); for (i = 0; i < 3; i++) v += Frame() / 3; return v; }
int main(void)
{
    HMODULE m = LoadLibraryA("mfplat.dll"), f = LoadLibraryA("mf.dll"), r = LoadLibraryA("mfreadwrite.dll"), o = LoadLibraryA("ole32.dll"); IMFAttributes *a = NULL; IMFActivate **d; UINT32 n = 0, i; IMFMediaSource *s = NULL; IMFMediaType *ty; UINT64 z;
    LONG lo = -1, hi = -1, st = -1, de = -1, fl = -1, v = -1, k, last = -1, best = 0; double top = 0, q; DWORD t; int moves = 0, run;
    HRESULT (WINAPI *Start)(ULONG, DWORD) = (void *)GetProcAddress(m, "MFStartup"); HRESULT (WINAPI *Attr)(IMFAttributes **, UINT32) = (void *)GetProcAddress(m, "MFCreateAttributes"); HRESULT (WINAPI *Enum)(IMFAttributes *, IMFActivate ***, UINT32 *) = (void *)GetProcAddress(f, "MFEnumDeviceSources"); HRESULT (WINAPI *Make)(IMFMediaSource *, IMFAttributes *, IMFSourceReader **) = (void *)GetProcAddress(r, "MFCreateSourceReaderFromMediaSource"); HRESULT (WINAPI *Init)(LPVOID, DWORD) = (void *)GetProcAddress(o, "CoInitializeEx");
    Init(NULL, COINIT_MULTITHREADED); Start(MF_VERSION, 0); Attr(&a, 1); IMFAttributes_SetGUID(a, &SourceType, &SourceVideo); Enum(a, &d, &n);
    for (i = 0; i < n; i++) { Control = NULL; if (FAILED(IMFActivate_ActivateObject(d[i], &IidSource, (void **)&s))) continue; IMFMediaSource_QueryInterface(s, &IidControl, (void **)&Control); HRESULT hr = Control ? IAMCameraControl_GetRange(Control, FOCUS, &lo, &hi, &st, &de, &fl) : E_NOINTERFACE; printf("camera %u of %u: range %08lx\n", i, n, hr); if (SUCCEEDED(hr)) break; IMFMediaSource_Shutdown(s); s = NULL; }
    if (!s) { printf("FAIL: no camera with focus\n"); return 1; }
    printf("range %ld to %ld, step %ld, default %ld, flags %ld\n", lo, hi, st, de, fl); CHECK(lo == 0 && hi == 1150 && st == 1 && de == 0 && fl == (AUTO | MANUAL));
    CHECK(SUCCEEDED(IAMCameraControl_Get(Control, FOCUS, &v, &fl)) && fl == AUTO);
    CHECK(FAILED(IAMCameraControl_Set(Control, FOCUS, hi + 1, MANUAL))); CHECK(FAILED(IAMCameraControl_Set(Control, FOCUS, -1, MANUAL))); CHECK(FAILED(IAMCameraControl_Set(Control, FOCUS, 0, 3)));
    CHECK(SUCCEEDED(IAMCameraControl_Set(Control, FOCUS, 100, MANUAL))); CHECK(SUCCEEDED(IAMCameraControl_Get(Control, FOCUS, &v, &fl)) && v == 100 && fl == MANUAL);
    if (FAILED(Make(s, NULL, &Read)) || FAILED(IMFSourceReader_GetNativeMediaType(Read, 0xfffffffc, 2, &ty)) || FAILED(IMFSourceReader_SetCurrentMediaType(Read, 0xfffffffc, NULL, ty))) { printf("FAIL: no reader\n"); return 1; }
    IMFMediaType_GetUINT64(ty, &FrameSize, &z); W = z >> 32; H = (int)z; printf("%dx%d\n", W, H); After(40);
    /* After each search the neighbourhood of its result, there and back, so that a slow change of the scene cancels out */
    for (run = 0; run < 5; run++) {
        double sum[25] = { 0 }; LONG at[25], rest; int c = 0, x, b = 0, z0 = 0;
        IAMCameraControl_Set(Control, FOCUS, run & 1 ? hi : 0, MANUAL); After(5); CHECK(SUCCEEDED(IAMCameraControl_Set(Control, FOCUS, 0, AUTO))); t = GetTickCount(); DWORD end = 0; moves = 0; last = -1;
        while (GetTickCount() - t < 3500) { Frame(); IAMCameraControl_Get(Control, FOCUS, &v, &fl); if (v != last) { last = v; moves++; end = GetTickCount() - t; } }
        CHECK(fl == AUTO); rest = v;
        for (k = -240; k <= 240; k += 40) if (rest + k >= lo && rest + k <= hi) at[c++] = rest + k;
        for (x = 0; x < 2 * c; x++) { int y = x < c ? x : 2 * c - 1 - x; IAMCameraControl_Set(Control, FOCUS, at[y], MANUAL); sum[y] += After(3) / 2; }
        for (x = 0; x < c; x++) { if (sum[x] > sum[b]) b = x; if (at[x] == rest) z0 = x; }
        printf("search %d: rests at %ld after %lu ms, %d moves; best nearby %ld; there %.0f%% of the best sharpness\n   ", run, rest, end, moves, at[b], sum[z0] * 100 / sum[b]); for (x = 0; x < c; x++) printf(" %ld=%.0f", at[x], sum[x]); printf("\n"); fflush(NULL); }
    IMFSourceReader_Release(Read); IMFMediaSource_Shutdown(s); printf("focuscheck: %d failures\n", Bad); fflush(NULL); return Bad;
}
