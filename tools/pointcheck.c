/* The newer focus controls of the first camera that has them: answers, completion events, cancelling, and focus on three regions. usage: pointcheck */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <ks.h>
#include <ksmedia.h>
#include <stdio.h>
DEFINE_GUID(SourceType, 0xc60ac5fe, 0x252a, 0x478f, 0xa0, 0xef, 0xbc, 0x8f, 0xa5, 0xf7, 0xca, 0xd3);
DEFINE_GUID(SourceVideo, 0x8ac3587a, 0x4ae7, 0x42d8, 0x99, 0xe0, 0x0a, 0x60, 0x13, 0xee, 0xf9, 0x0f);
DEFINE_GUID(FrameSize, 0x1652c33d, 0xd6b2, 0x4012, 0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d);
DEFINE_GUID(IidSource, 0x279a808d, 0xaec7, 0x40c8, 0x9c, 0x6b, 0xa6, 0xb4, 0x92, 0xc7, 0x8a, 0x66);
DEFINE_GUID(IidControl, 0x28f54685, 0x06fd, 0x11d2, 0xb2, 0x7a, 0x00, 0xa0, 0xc9, 0x22, 0x31, 0x96);
DEFINE_GUID(SetExtended, 0x1cb79112, 0xc0d2, 0x4213, 0x9c, 0xa6, 0xcd, 0x4f, 0xdb, 0x92, 0x79, 0x72);
DEFINE_GUID(SetEvents, 0x571c92c9, 0x13a2, 0x47e3, 0xa6, 0x49, 0xd2, 0xa7, 0x78, 0x16, 0x63, 0x84);
#define AUTO 1
#define MANUAL 2
#define LOCK 4
#define CONTINUOUS 0x100
#define FULL 0x40000
#define CANCEL 0x8000000000000000ULL
#define MODE KSPROPERTY_CAMERACONTROL_EXTENDED_FOCUSMODE
#define STATE KSPROPERTY_CAMERACONTROL_EXTENDED_FOCUSSTATE
#define LIMITS KSPROPERTY_CAMERACONTROL_EXTENDED_ROI_CONFIGCAPS
#define REGION KSPROPERTY_CAMERACONTROL_EXTENDED_ROI_ISPCONTROL
typedef struct CTL CTL;
struct CTL { const struct { HRESULT (WINAPI *Q)(CTL *, REFIID, void **); ULONG (WINAPI *A)(CTL *); ULONG (WINAPI *R)(CTL *);
    HRESULT (WINAPI *Property)(CTL *, PKSPROPERTY, ULONG, void *, ULONG, ULONG *); HRESULT (WINAPI *Method)(CTL *, PKSMETHOD, ULONG, void *, ULONG, ULONG *); HRESULT (WINAPI *Event)(CTL *, PKSEVENT, ULONG, void *, ULONG, ULONG *); } *v; };
typedef struct { KSCAMERA_EXTENDEDPROP_HEADER h; KSCAMERA_EXTENDEDPROP_VIDEOPROCSETTING s; } FOCUS;
typedef struct { KSCAMERA_EXTENDEDPROP_HEADER h; KSCAMERA_EXTENDEDPROP_ROI_ISPCONTROLHEADER l; KSCAMERA_EXTENDEDPROP_ROI_ISPCONTROL c; KSCAMERA_EXTENDEDPROP_ROI_FOCUS f; } ROI;
static IMFSourceReader *Read; static CTL *Control; static HANDLE Done[2]; static int W, H, Bad; static double Mean;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); Bad++; } } while (0)
static HRESULT Call(ULONG type, ULONG id, void *d, ULONG n) { KSPROPERTY p; ULONG got = 0; p.Set = SetExtended; p.Id = id; p.Flags = type; return Control->v->Property(Control, &p, sizeof(p), d, n, &got); }
static HRESULT SetMode(ULONGLONG flags, LONG value) { FOCUS f; ZeroMemory(&f, sizeof(f)); f.h.Version = 1; f.h.PinId = ~0u; f.h.Size = sizeof(f); f.h.Flags = flags; f.s.VideoProc.Value.l = value; return Call(KSPROPERTY_TYPE_SET, MODE, &f, sizeof(f)); }
static FOCUS GetMode(void) { FOCUS f; ZeroMemory(&f, sizeof(f)); CHECK(SUCCEEDED(Call(KSPROPERTY_TYPE_GET, MODE, &f, sizeof(f)))); return f; }
static ULONG State(void) { struct { KSCAMERA_EXTENDEDPROP_HEADER h; ULONGLONG v; } s; ZeroMemory(&s, sizeof(s)); CHECK(SUCCEEDED(Call(KSPROPERTY_TYPE_GET, STATE, &s, sizeof(s)))); return (ULONG)s.h.Flags; }
/* x and y in percent of the picture; negative x clears the region */
static HRESULT SetRegion(int x, int y, ULONGLONG flags, ULONGLONG head)
{
    ROI r; ULONG n = x < 0 ? 48 : sizeof(r); ZeroMemory(&r, sizeof(r)); r.h.Version = 1; r.h.PinId = ~0u; r.h.Size = n; r.h.Flags = head; r.l.Size = n - sizeof(r.h); r.l.ControlCount = x >= 0; r.c.ControlId = MODE; r.c.ROICount = 1;
    r.f.ROIInfo.Region.left = (LONG)((x - 10) * 21474836LL); r.f.ROIInfo.Region.right = (LONG)((x + 10) * 21474836LL); r.f.ROIInfo.Region.top = (LONG)((y - 8) * 21474836LL); r.f.ROIInfo.Region.bottom = (LONG)((y + 8) * 21474836LL); r.f.ROIInfo.Flags = flags; r.f.ROIInfo.Weight = 100;
    return Call(KSPROPERTY_TYPE_SET, REGION, &r, n);
}
static double Frame(int cx, int cy)
{
    IMFSample *s = NULL; IMFMediaBuffer *b = NULL; DWORD st, fl, len; LONGLONG t; BYTE *p; double q = 0, m = 0; int x, y, n = 0;
    while (!s) if (FAILED(IMFSourceReader_ReadSample(Read, 0xfffffffc, 0, &st, &fl, &t, &s)) || fl & 3) { printf("FAIL: no frame\n"); fflush(NULL); exit(1); }
    if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s, &b)) && SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &len))) {
        for (y = H * (cy - 8) / 100; y < H * (cy + 8) / 100; y += 2) for (x = W * (cx - 10) / 100; x < W * (cx + 10) / 100; x++, n++) { int c = p[y * W + x], r = p[y * W + x + 2] - c, d = p[(y + 2) * W + x] - c; q += r * r + d * d; m += c; }
        IMFMediaBuffer_Unlock(b); }
    if (b) IMFMediaBuffer_Release(b);
    IMFSample_Release(s); m /= n; Mean = m; return q / n / (m * m) * 10000;
}
static double After(int frames, int x, int y) { double v = 0; int i; for (i = 0; i < frames; i++) Frame(x, y); for (i = 0; i < 2; i++) v += Frame(x, y) / 2; return v; }
/* Milliseconds until the event, with frames read meanwhile */
static int Wait(int which) { DWORD t = GetTickCount(); while (GetTickCount() - t < 4000) { if (WaitForSingleObject(Done[which], 0) == WAIT_OBJECT_0) return GetTickCount() - t; Frame(50, 50); } return -1; }
static BOOL Quiet(void) { return WaitForSingleObject(Done[0], 0) == WAIT_TIMEOUT && WaitForSingleObject(Done[1], 0) == WAIT_TIMEOUT; }
int main(void)
{
    HMODULE m = LoadLibraryA("mfplat.dll"), f = LoadLibraryA("mf.dll"), r = LoadLibraryA("mfreadwrite.dll"), o = LoadLibraryA("ole32.dll"); IMFAttributes *a = NULL; IMFActivate **d; UINT32 n = 0, i; IMFMediaSource *s = NULL; IMFMediaType *ty; UINT64 z; int k, ms; static const int At[3][2] = { { 50, 50 }, { 20, 20 }, { 80, 80 } };
    struct { KSCAMERA_EXTENDEDPROP_HEADER h; KSCAMERA_EXTENDEDPROP_ROI_CONFIGCAPSHEADER l; KSCAMERA_EXTENDEDPROP_ROI_CONFIGCAPS c; } Caps; ROI R; FOCUS F;
    HRESULT (WINAPI *Start)(ULONG, DWORD) = (void *)GetProcAddress(m, "MFStartup"); HRESULT (WINAPI *Attr)(IMFAttributes **, UINT32) = (void *)GetProcAddress(m, "MFCreateAttributes"); HRESULT (WINAPI *Enum)(IMFAttributes *, IMFActivate ***, UINT32 *) = (void *)GetProcAddress(f, "MFEnumDeviceSources"); HRESULT (WINAPI *Make)(IMFMediaSource *, IMFAttributes *, IMFSourceReader **) = (void *)GetProcAddress(r, "MFCreateSourceReaderFromMediaSource"); HRESULT (WINAPI *Init)(LPVOID, DWORD) = (void *)GetProcAddress(o, "CoInitializeEx");
    Init(NULL, COINIT_MULTITHREADED); Start(MF_VERSION, 0); Attr(&a, 1); IMFAttributes_SetGUID(a, &SourceType, &SourceVideo); Enum(a, &d, &n);
    for (i = 0; i < n; i++) { HRESULT hr = E_FAIL; if (FAILED(IMFActivate_ActivateObject(d[i], &IidSource, (void **)&s))) continue; Control = NULL; IMFMediaSource_QueryInterface(s, &IidControl, (void **)&Control); ZeroMemory(&Caps, sizeof(Caps)); if (Control) hr = Call(KSPROPERTY_TYPE_GET, LIMITS, &Caps, sizeof(Caps)); printf("camera %u of %u: regions %08lx\n", i, n, hr); if (SUCCEEDED(hr)) break; IMFMediaSource_Shutdown(s); s = NULL; }
    if (!s) { printf("FAIL: no camera with focus regions\n"); fflush(NULL); return 1; }
    CHECK(Caps.h.Size == 64 && Caps.l.ConfigCapCount == 1 && Caps.c.ControlId == MODE && Caps.c.MaxNumberOfROIs == 1);
    F = GetMode(); printf("mode %I64x, capabilities %I64x, %ld to %ld, state %lu\n", F.h.Flags, F.h.Capability, F.s.Min, F.s.Max, State()); CHECK(F.h.Flags == (AUTO | FULL) && F.h.Capability == 0xC000000000040107ULL && F.s.Max == 1150 && State() == 0);
    ZeroMemory(&R, sizeof(R)); CHECK(FAILED(Call(KSPROPERTY_TYPE_GET, REGION, &R, 47))); CHECK(SUCCEEDED(Call(KSPROPERTY_TYPE_GET, REGION, &R, sizeof(R))) && R.h.Size == 48 && !R.l.ControlCount);
    for (k = 0; k < 2; k++) { KSEVENT e; KSEVENTDATA t; ULONG got = 0; Done[k] = CreateEventA(NULL, FALSE, FALSE, NULL); e.Set = SetEvents; e.Id = k ? REGION : MODE; e.Flags = KSEVENT_TYPE_ENABLE; ZeroMemory(&t, sizeof(t)); t.NotificationType = KSEVENTF_EVENT_HANDLE; t.EventHandle.Event = Done[k]; HRESULT hr = Control->v->Event(Control, &e, sizeof(e), &t, sizeof(t), &got); if (FAILED(hr)) { printf("FAIL: event %d: %08lx\n", k, hr); fflush(NULL); return 1; } }
    CHECK(FAILED(SetMode(AUTO | MANUAL, 0))); CHECK(FAILED(SetMode(MANUAL, 1151))); CHECK(FAILED(SetMode(CANCEL, 0))); CHECK(Quiet());
    CHECK(SUCCEEDED(SetMode(AUTO, 0)) && WaitForSingleObject(Done[0], 100) == WAIT_OBJECT_0); printf("without a stream the search ends with result %08lx\n", GetMode().h.Result);
    if (FAILED(Make(s, NULL, &Read)) || FAILED(IMFSourceReader_GetNativeMediaType(Read, 0xfffffffc, 2, &ty)) || FAILED(IMFSourceReader_SetCurrentMediaType(Read, 0xfffffffc, NULL, ty))) { printf("FAIL: no reader\n"); fflush(NULL); return 1; }
    IMFMediaType_GetUINT64(ty, &FrameSize, &z); W = z >> 32; H = (int)z; printf("%dx%d\n", W, H); After(40, 50, 50); CHECK(Quiet());
    CHECK(SUCCEEDED(SetMode(MANUAL, 600))); ms = Wait(0); F = GetMode(); printf("manual 600: done after %d ms, at %ld\n", ms, F.s.VideoProc.Value.l); CHECK(ms >= 0 && F.s.VideoProc.Value.l == 600 && F.h.Flags == MANUAL);
    CHECK(SUCCEEDED(SetMode(AUTO | LOCK, 0))); CHECK(State() == 2); for (k = 0; k < 8; k++) Frame(50, 50); CHECK(Quiet()); CHECK(SUCCEEDED(SetMode(CANCEL, 0))); ms = Wait(0); F = GetMode(); printf("cancelled: event after %d ms, result %08lx, back at %ld, mode %I64x\n", ms, F.h.Result, F.s.VideoProc.Value.l, F.h.Flags); CHECK(ms == 0 && F.s.VideoProc.Value.l == 600 && F.h.Flags == MANUAL && F.h.Result == 0xC0000120);
    CHECK(SUCCEEDED(SetMode(CONTINUOUS, 0)) && WaitForSingleObject(Done[0], 100) == WAIT_OBJECT_0); fflush(NULL);
    for (k = 0; k < 6; k++) {
        int x = At[k % 3][0], y = At[k % 3][1], p, best = 0; double top = 0, here = 0, q; LONG at;
        CHECK(SUCCEEDED(SetMode(MANUAL, k & 1 ? 1150 : 0))); Wait(0); CHECK(SUCCEEDED(SetRegion(x, y, AUTO | LOCK, 0))); ms = Wait(1); CHECK(ms > 0 && WaitForSingleObject(Done[0], 0) == WAIT_TIMEOUT); F = GetMode(); at = F.s.VideoProc.Value.l;
        printf("region %d,%d: done after %d ms, state %lu, at %ld;", x, y, ms, State(), at); CHECK(F.h.Flags == (AUTO | LOCK | FULL) && State() >= 3); here = After(0, x, y);
        for (p = 0; p <= 1150; p += 115) { SetMode(MANUAL, p); q = After(2, x, y); if (q > top) { top = q; best = p; } }
        WaitForSingleObject(Done[0], 0); SetMode(MANUAL, at); q = After(3, x, y); WaitForSingleObject(Done[0], 0); printf(" brightness %.0f, sharpness %.1f and %.1f, best of the sweep %.1f at %d\n", Mean, here, q, top, best); fflush(NULL); }
    CHECK(SUCCEEDED(SetRegion(-1, 0, 0, 0)) && WaitForSingleObject(Done[1], 100) == WAIT_OBJECT_0); CHECK(SUCCEEDED(Call(KSPROPERTY_TYPE_GET, REGION, &R, sizeof(R))) && !R.l.ControlCount);
    IMFSourceReader_Release(Read); IMFMediaSource_Shutdown(s); printf("pointcheck: %d failures\n", Bad); fflush(NULL); return Bad;
}
