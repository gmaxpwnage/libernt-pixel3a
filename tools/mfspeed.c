/* mfspeed file [software|profile]: decodes a video with Media Foundation's source reader, on the GPU unless "software"; counts the pictures, where they are and how long they take */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <stdio.h>
#include <d3d11.h>
#include <d3d10.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
static void Say(const char *f, ...) { char b[512]; va_list v; DWORD n; va_start(v, f); _vsnprintf(b, 511, f, v); va_end(v); b[511] = 0; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, (DWORD)strlen(b), &n, NULL); }
#include <tlhelp32.h>
/* "profile": every 3 ms, where is each thread of this process? Stacks with the most samples at the end */
#define DEPTH 9
static struct { ULONG64 f[DEPTH]; DWORD n; } Stacks[4000]; static DWORD StackCount, Samples; static volatile LONG Stop, Go;
static DWORD WINAPI Profile(LPVOID p)
{
    DWORD me = GetCurrentThreadId(); HANDLE t[64]; DWORD id[64], n = 0, i, k, j; THREADENTRY32 e; (void)p;
    while (!Go) Sleep(1);
    while (!Stop) {
        if (!(Samples % 50)) { HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); for (i = 0; i < n; i++) CloseHandle(t[i]); n = 0; e.dwSize = sizeof(e); if (Thread32First(s, &e)) do if (e.th32OwnerProcessID == GetCurrentProcessId() && e.th32ThreadID != me && n < 64 && (t[n] = OpenThread(THREAD_ALL_ACCESS, FALSE, e.th32ThreadID))) id[n++] = e.th32ThreadID; while (Thread32Next(s, &e)); CloseHandle(s); }
        for (i = 0; i < n; i++) {
            CONTEXT c; ULONG64 f[DEPTH] = { 0 }, x[2], fp; c.ContextFlags = CONTEXT_FULL;
            if (SuspendThread(t[i]) == ~0u) continue;
            if (GetThreadContext(t[i], &c)) { f[0] = c.Pc; f[1] = c.Lr; fp = c.Fp; for (k = 2; k < DEPTH && fp && !(fp & 7) && ReadProcessMemory(GetCurrentProcess(), (void *)fp, x, 16, NULL); k++) { f[k] = x[1]; if (x[0] <= fp) break; fp = x[0]; } }
            ResumeThread(t[i]);
            for (j = 0; j < StackCount && memcmp(Stacks[j].f, f, sizeof(f)); j++) ;
            if (j == StackCount && j < 4000) { memcpy(Stacks[j].f, f, sizeof(f)); StackCount++; } if (j < 4000) Stacks[j].n++;
        }
        Samples++; Sleep(3);
    }
    Say("%lu samples, %lu stacks\n", Samples, StackCount);
    for (k = 0; k < 45; k++) { char l[600], *o = l; DWORD b = 0; for (j = 1; j < StackCount; j++) if (Stacks[j].n > Stacks[b].n) b = j; if (Stacks[b].n < 2) break;
        o += sprintf(o, "%lu:", Stacks[b].n);
        for (j = 0; j < DEPTH && Stacks[b].f[j]; j++) { HMODULE m = NULL; char w[260] = "?", *q; GetModuleHandleExA(6, (char *)Stacks[b].f[j], &m); if (m) GetModuleFileNameA(m, w, 260); q = strrchr(w, 92); o += sprintf(o, " %.14s+%lx", q ? q + 1 : w, (DWORD)(Stacks[b].f[j] - (ULONG64)m)); }
        Say("%s\n", l); Stacks[b].n = 0; }
    return 0;
}
#define TRY(x) do { HRESULT r_ = (x); if (FAILED(r_)) { Say("line %d: %08lx\n", __LINE__, r_); return 1; } } while (0)
int main(int c, char **v)
{
    ID3D11Device *d = NULL; ID3D10Multithread *m; IMFDXGIDeviceManager *g; IMFAttributes *a; IMFSourceReader *r; IMFMediaType *t; WCHAR n[260]; UINT token; HANDLE prof; BOOL sw = c > 2 && *v[2] == 's'; DWORD flags = 0, i = 0, surfaces = 0; LARGE_INTEGER b, e, f; UINT64 size = 0;
    MultiByteToWideChar(CP_ACP, 0, v[1], -1, n, 260);
    TRY(CoInitializeEx(NULL, COINIT_MULTITHREADED)); TRY(MFStartup(MF_VERSION, MFSTARTUP_FULL)); TRY(MFCreateAttributes(&a, 3));
    prof = CreateThread(NULL, 0, Profile, NULL, 0, NULL); if (!sw) {
        TRY(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_VIDEO_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &d, NULL, NULL));
        TRY(ID3D11Device_QueryInterface(d, &IID_ID3D10Multithread, (void **)&m)); ID3D10Multithread_SetMultithreadProtected(m, TRUE);
        TRY(MFCreateDXGIDeviceManager(&token, &g)); TRY(IMFDXGIDeviceManager_ResetDevice(g, (IUnknown *)d, token));
        TRY(IMFAttributes_SetUnknown(a, &MF_SOURCE_READER_D3D_MANAGER, (IUnknown *)g)); TRY(IMFAttributes_SetUINT32(a, &MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE));
    }
    TRY(MFCreateSourceReaderFromURL(n, a, &r));
    TRY(MFCreateMediaType(&t)); IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Video); IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFVideoFormat_NV12);
    TRY(IMFSourceReader_SetStreamSelection(r, MF_SOURCE_READER_ALL_STREAMS, FALSE)); TRY(IMFSourceReader_SetStreamSelection(r, MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE));
    TRY(IMFSourceReader_SetCurrentMediaType(r, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, t));
    Go = c > 2 && !sw; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&b);
    while (!(flags & MF_SOURCE_READERF_ENDOFSTREAM)) {
        IMFSample *s = NULL; IMFMediaBuffer *q; IMFDXGIBuffer *x; LONGLONG when; DWORD stream;
        TRY(IMFSourceReader_ReadSample(r, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &stream, &flags, &when, &s));
        if (flags & MF_SOURCE_READERF_ERROR) { Say("error after %lu pictures\n", i); return 1; }
        if (!s) continue;
        if (SUCCEEDED(IMFSample_GetBufferByIndex(s, 0, &q))) { if (SUCCEEDED(IMFMediaBuffer_QueryInterface(q, &IID_IMFDXGIBuffer, (void **)&x))) { surfaces++; IMFDXGIBuffer_Release(x); } IMFMediaBuffer_Release(q); }
        IMFSample_Release(s); i++;
    }
    QueryPerformanceCounter(&e); IMFSourceReader_GetCurrentMediaType(r, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &t); IMFMediaType_GetUINT64(t, &MF_MT_FRAME_SIZE, &size);
    Say("%s: %lux%lu, %lu pictures, %lu of them on the GPU, %.2f ms each\n", v[1], (DWORD)(size >> 32), (DWORD)size, i, surfaces, (e.QuadPart - b.QuadPart) * 1000.0 / f.QuadPart / (i ? i : 1));
    if (Go) { Stop = 1; WaitForSingleObject(prof, 20000); }
    return 0;
}
