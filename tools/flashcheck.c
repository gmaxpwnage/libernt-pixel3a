/* Checks the camera flash through the interfaces of Windows: the lamp device and the torch control of the rear camera. Compares the pictures' brightness.
   usage: flashcheck lamp | flashcheck torch. It lights the LED for a few seconds. */
#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <cfgmgr32.h>
#include <ks.h>
#include <ksmedia.h>
#include <lamp.h>
#include <stdio.h>
#include <stdlib.h>
DEFINE_GUID(VideoCamera, 0xe5323777, 0xf976, 0x4f5b, 0x9b, 0x55, 0xb9, 0x46, 0x99, 0xc4, 0x6e, 0x44);
DEFINE_GUID(TypeVideo, 0x73646976, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);
DEFINE_GUID(TypeNv12, 0x3231564e, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);
DEFINE_GUID(TypeInfo, 0x05589f80, 0xc356, 0x11ce, 0xbf, 0x01, 0x00, 0xaa, 0x00, 0x55, 0x59, 0x5a);
DEFINE_GUID(Extended, 0x1cb79112, 0xc0d2, 0x4213, 0x9c, 0xa6, 0xcd, 0x4f, 0xdb, 0x92, 0x79, 0x72);
DEFINE_GUID(Standard, 0x1a8766a0, 0x62ce, 0x11cf, 0xa5, 0xd6, 0x28, 0xdb, 0x04, 0xc1, 0x00, 0x00);
DEFINE_GUID(StandardMedium, 0x4747b320, 0x62ce, 0x11cf, 0xa5, 0xd6, 0x28, 0xdb, 0x04, 0xc1, 0x00, 0x00);
DEFINE_GUID(Connection, 0x1d58c920, 0xac9b, 0x11cf, 0xa5, 0xd6, 0x28, 0xdb, 0x04, 0xc1, 0x00, 0x00);
#define W 480
#define H 640
static CONFIGRET (WINAPI *ListSize)(PULONG, LPGUID, DEVINSTID_W, ULONG);
static CONFIGRET (WINAPI *List)(LPGUID, DEVINSTID_W, PWSTR, ULONG, ULONG);
static CONFIGRET (WINAPI *Register)(PCM_NOTIFY_FILTER, PVOID, PCM_NOTIFY_CALLBACK, PHCMNOTIFICATION);
static volatile LONG Lost, Available, Bad;
static BYTE Frame[W * H * 3 / 2];

static void Check(int ok, const char *what) { DWORD e = GetLastError(); printf("%s: %s (%lu)\n", ok ? "ok" : "FAIL", what, ok ? 0 : e); if (!ok) Bad++; fflush(NULL); }
static BOOL Find(const GUID *g, const WCHAR *end, WCHAR *path)
{
    WCHAR *l, *p; ULONG n = 0; BOOL f = FALSE;

    if (ListSize(&n, (GUID *)g, NULL, 0) || n < 2) return FALSE;
    l = calloc(n, 2); if (!l || List((GUID *)g, NULL, l, n, 0)) return FALSE;
    for (p = l; *p && !f; p += lstrlenW(p) + 1) if (!lstrcmpiW(wcsrchr(p, '\\') + 1, end)) { lstrcpyW(path, p); f = TRUE; }
    free(l); return f;
}
static DWORD Ask(HANDLE h, DWORD c, void *in, DWORD i, void *out, DWORD o, DWORD *got) { DWORD n = 0; BOOL r = DeviceIoControl(h, c, in, i, out, o, &n, NULL); if (got) *got = n; return r ? 0 : GetLastError(); }
static DWORD Level(HANDLE h, BYTE v) { return Ask(h, IOCTL_LAMP_SET_INTENSITY_WHITE, &v, 1, NULL, 0, NULL); }
static DWORD Light(HANDLE h, BOOLEAN v) { return Ask(h, IOCTL_LAMP_SET_EMITTING_LIGHT, &v, 1, NULL, 0, NULL); }
static DWORD CALLBACK Told(HCMNOTIFICATION n, PVOID c, CM_NOTIFY_ACTION a, PCM_NOTIFY_EVENT_DATA d, DWORD s)
{
    if (a == CM_NOTIFY_ACTION_DEVICECUSTOMEVENT) { if (IsEqualGUID(&d->u.DeviceHandle.EventGuid, &GUID_LAMP_RESOURCES_LOST)) InterlockedIncrement(&Lost); if (IsEqualGUID(&d->u.DeviceHandle.EventGuid, &GUID_LAMP_RESOURCES_AVAILABLE)) InterlockedIncrement(&Available); }
    return 0;
}
static HANDLE OpenLamp(const WCHAR *path) { return CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); }
static void Lamp(const WCHAR *path)
{
    HANDLE h = OpenLamp(path), k; BYTE b[4] = { 9, 9, 9, 9 }; DWORD v = 7, n; LAMP_MODE m = LAMP_MODE_COLOR; static const BYTE Steps[] = { 1, 25, 50, 100, 0 }; int i;

    Check(h != INVALID_HANDLE_VALUE, "open the lamp"); if (h == INVALID_HANDLE_VALUE) return;
    k = OpenLamp(path); Check(k == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED, "a second program is refused");
    Check(!Ask(h, IOCTL_LAMP_GET_CAPABILITIES_WHITE, NULL, 0, b, 1, &n) && n == 1 && b[0] == 1, "white, adjustable");
    Check(!Ask(h, IOCTL_LAMP_GET_CAPABILITIES_COLOR, NULL, 0, b, 2, &n) && n == 2 && !b[0] && !b[1], "no colour");
    n = Ask(h, IOCTL_LAMP_SET_MODE, &m, 4, NULL, 0, NULL); Check(n == ERROR_NOT_SUPPORTED, "colour mode refused");
    Check(!Ask(h, IOCTL_LAMP_GET_MODE, NULL, 0, &v, 4, &n) && n == 4 && v == LAMP_MODE_WHITE, "white mode");
    Check(!Ask(h, IOCTL_LAMP_GET_EMITTING_LIGHT, NULL, 0, &v, 4, &n) && n == 4 && !v, "dark at first");
    Check(Level(h, 101) == ERROR_INVALID_PARAMETER, "101 percent refused");
    Check(!Level(h, 1) && !Light(h, TRUE), "light");
    for (i = 0; i < 5; i++) { n = Level(h, Steps[i]); v = 0; printf("%u percent: %lu\n", Steps[i], n); Check(!n && !Ask(h, IOCTL_LAMP_GET_EMITTING_LIGHT, NULL, 0, &v, 4, NULL) && v == 1, "emitting"); Sleep(700); }
    Check(!Light(h, FALSE), "dark"); Check(!Level(h, 50) && !Light(h, TRUE), "light again"); CloseHandle(h);
    h = OpenLamp(path); v = 1; Check(h != INVALID_HANDLE_VALUE && !Ask(h, IOCTL_LAMP_GET_EMITTING_LIGHT, NULL, 0, &v, 4, NULL) && !v, "dark after its program closed it"); CloseHandle(h);
}
static DWORD Torch(HANDLE f, BOOL set, ULONGLONG mode, ULONGLONG power, KSCAMERA_EXTENDEDPROP_HEADER *back)
{
    struct { KSCAMERA_EXTENDEDPROP_HEADER h; KSCAMERA_EXTENDEDPROP_VALUE v; } d; KSPROPERTY p; DWORD e;

    ZeroMemory(&d, sizeof(d)); p.Set = Extended; p.Id = KSPROPERTY_CAMERACONTROL_EXTENDED_TORCHMODE; p.Flags = set ? KSPROPERTY_TYPE_SET : KSPROPERTY_TYPE_GET;
    d.h.Version = 1; d.h.PinId = KSCAMERA_EXTENDEDPROP_FILTERSCOPE; d.h.Size = sizeof(d); d.h.Flags = mode; d.v.Value.ull = power;
    e = Ask(f, IOCTL_KS_PROPERTY, &p, sizeof(p), &d, sizeof(d), NULL); if (back) *back = d.h; return e;
}
static DWORD State(HANDLE pin, KSSTATE s) { KSPROPERTY p; p.Set = Connection; p.Id = KSPROPERTY_CONNECTION_STATE; p.Flags = KSPROPERTY_TYPE_SET; return Ask(pin, IOCTL_KS_PROPERTY, &p, sizeof(p), &s, sizeof(s), NULL); }
/* The mean brightness after some frames, in hundredths. The automatic exposure hides a change after some frames, so all are kept: Peak is the brightest. */
static unsigned Peak, Floor;
static unsigned Look(HANDLE pin, int frames, const char *what)
{
    unsigned mean = 0;
    struct { KSSTREAM_HEADER h; KS_FRAME_INFO i; } s; DWORD e = 0, k; ULONG64 sum = 0;

    Peak = 0; Floor = 99999; printf("%s:", what);
    while (frames-- && !e) { ZeroMemory(&s, sizeof(s)); s.h.Size = sizeof(s); s.i.ExtendedHeaderSize = sizeof(s.i); s.h.Data = Frame; s.h.FrameExtent = sizeof(Frame); e = Ask(pin, IOCTL_KS_READ_STREAM, NULL, 0, &s, sizeof(s), NULL);
        for (k = 0, sum = 0; k < W * H; k++) sum += Frame[k];
        mean = (unsigned)(sum * 100 / (W * H)); if (mean > Peak) Peak = mean; if (mean < Floor) Floor = mean; printf(" %u", mean / 100); }
    printf("\n"); if (e) { printf("read %lu\n", e); Bad++; return 0; }
    return mean;
}
static void Camera(const WCHAR *path, const WCHAR *lamp)
{
    DWORD (WINAPI *Create)(HANDLE, PKSPIN_CONNECT, ACCESS_MASK, PHANDLE) = (void *)GetProcAddress(LoadLibraryA("ksuser.dll"), "KsCreatePin");
    struct { KSPIN_CONNECT c; KS_DATAFORMAT_VIDEOINFOHEADER f; } r; KS_BITMAPINFOHEADER *b = &r.f.VideoInfoHeader.bmiHeader; KSCAMERA_EXTENDEDPROP_HEADER d;
    HANDLE f = OpenLamp(path), h = OpenLamp(lamp), pin = NULL; HCMNOTIFICATION note; CM_NOTIFY_FILTER q; DWORD e, v; BYTE x; unsigned Dark, Low, High, After;

    Check(f != INVALID_HANDLE_VALUE && h != INVALID_HANDLE_VALUE, "open camera and lamp"); if (f == INVALID_HANDLE_VALUE || h == INVALID_HANDLE_VALUE) return;
    ZeroMemory(&q, sizeof(q)); q.cbSize = sizeof(q); q.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE; q.u.DeviceHandle.hTarget = h;
    e = Register ? Register(&q, NULL, Told, &note) : 999; printf("register %lu\n", e); Check(!e, "register for notifications");
    e = Torch(f, FALSE, 0, 0, &d); printf("torch %lu: version %lu pin %lx size %lu flags %I64x can %I64x\n", e, d.Version, d.PinId, d.Size, d.Flags, d.Capability); Check(!e && d.Capability == 3 && !d.Flags, "torch control");
    e = Torch(f, TRUE, 4, 0, NULL); Check(e == ERROR_INVALID_PARAMETER, "unknown mode refused");
    ZeroMemory(&r, sizeof(r)); r.c.Interface.Set = Standard; r.c.Medium.Set = StandardMedium; r.c.Priority.PriorityClass = KSPRIORITY_NORMAL; r.c.Priority.PrioritySubClass = 1;
    r.f.DataFormat.FormatSize = sizeof(r.f); r.f.DataFormat.SampleSize = sizeof(Frame); r.f.DataFormat.MajorFormat = TypeVideo; r.f.DataFormat.SubFormat = TypeNv12; r.f.DataFormat.Specifier = TypeInfo;
    r.f.VideoInfoHeader.AvgTimePerFrame = 333333; b->biSize = sizeof(*b); b->biWidth = W; b->biHeight = H; b->biPlanes = 1; b->biBitCount = 12; b->biCompression = 0x3231564e; b->biSizeImage = sizeof(Frame);
    e = Create(f, &r.c, GENERIC_READ, &pin); printf("pin %lx\n", e); Check(!e, "create the pin"); if (e) return;
    Check(!Level(h, 20) && !Light(h, TRUE), "flashlight before the camera"); Sleep(500);
    e = State(pin, KSSTATE_ACQUIRE); if (!e) e = State(pin, KSSTATE_PAUSE); if (!e) e = State(pin, KSSTATE_RUN); Check(!e, "run"); if (e) return;
    Dark = Look(pin, 60, "dark");
    Check(Lost == 1 && !Available, "the flashlight program was told of the loss");
    e = Light(h, FALSE); printf("lamp while the camera runs: %lu\n", e); Check(e == ((ULONG (WINAPI *)(LONG))GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlNtStatusToDosError"))(0xC0000708), "lamp is in use");
    Check(!Ask(h, IOCTL_LAMP_GET_CAPABILITIES_WHITE, NULL, 0, &x, 1, NULL), "capabilities still work");
    Check(!Torch(f, TRUE, 2, 0, NULL), "torch at the minimum"); Look(pin, 30, "minimum"); Low = Peak;
    Check(!Torch(f, TRUE, 2, 100, NULL), "torch at the maximum"); Look(pin, 45, "maximum"); High = Peak;
    Check(!Torch(f, TRUE, 1, 0, NULL) && !Torch(f, FALSE, 0, 0, &d) && d.Flags == 1, "torch on"); Look(pin, 30, "on");
    Check(!Torch(f, TRUE, 0, 0, NULL), "torch off"); After = Look(pin, 45, "off");
    printf("brightness: dark %u, peak at minimum %u, peak at maximum %u, lowest when switched off %u, dark again %u (hundredths)\n", Dark, Low, High, Floor, After);
    Check(High > Dark + 500 && Floor + 500 < After, "the pictures show the light");
    Torch(f, TRUE, 1, 0, NULL); Sleep(300);
    State(pin, KSSTATE_PAUSE); State(pin, KSSTATE_ACQUIRE); State(pin, KSSTATE_STOP); Sleep(300);
    Check(Lost == 1 && Available == 1, "the flashlight program was told of the return");
    v = 1; Check(!Ask(h, IOCTL_LAMP_GET_EMITTING_LIGHT, NULL, 0, &v, 4, NULL) && !v, "dark after the camera"); Check(!Light(h, TRUE) && !Light(h, FALSE), "the lamp works again");
    CloseHandle(pin); CloseHandle(f); CloseHandle(h);
}
int main(int c, char **v)
{
    HMODULE m = LoadLibraryA("cfgmgr32.dll"); static WCHAR l[600], r[600];

    ListSize = (void *)GetProcAddress(m, "CM_Get_Device_Interface_List_SizeW"); List = (void *)GetProcAddress(m, "CM_Get_Device_Interface_ListW"); Register = (void *)GetProcAddress(m, "CM_Register_Notification");
    Check(Find(&GUID_DEVINTERFACE_LAMP, L"lamp", l), "lamp interface"); if (!*l) return 1;
    if (c > 1 && !strcmp(v[1], "torch")) { Check(Find(&VideoCamera, L"rear", r), "rear camera"); if (*r) Camera(r, l); } else Lamp(l);
    printf("flashcheck %s: %ld failures\n", c > 1 ? v[1] : "lamp", Bad); return Bad != 0;
}
