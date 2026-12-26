/* runs every test of the given test programs, each in its own process, as a small debugger that reports crashes
 * with module and offset. The results are printed and written to files.
 *   runtests [-o outdir] [-t seconds] [-only part-of-name] [-part 1/3] [-lines 14] program.exe...     -lines: how many lines of a failing test go to the log
 *   runtests [-o outdir] [-t seconds] -watch dwm.exe     follows a program that is running or gets started, with its debug messages
 *   runtests [-o outdir] [-t seconds] -run "command"     one command, its output and crashes are shown
 *   runtests -screen 1080x2220/6 | -say "text" | -zone file | -restart yes     requests to the log driver ramlog.sys
 *   runtests -adapters yes     the graphics adapters as programs see them
 *   runtests -threads dwm.exe     where every thread of a running program is, without stopping it
 *   runtests -t seconds [-every seconds] -screens 1080x2220/60     a small picture and the display's state every 10 seconds
 * With ramlog.sys running, results, and the important lines of failing tests, go to its log as well. */
#include <windows.h>
#include <winioctl.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ramlog/ramlog.h"
#include <libernt/drivers/qcomadreno.h>
#define COBJMACROS
#include <initguid.h>
#include <dxgi1_2.h>
#include <d3d11.h>
static HANDLE Ram = INVALID_HANDLE_VALUE;
static void ToRam(const char *b, size_t n) { DWORD r; if (Ram != INVALID_HANDLE_VALUE) DeviceIoControl(Ram, IOCTL_RAMLOG_WRITE, (void *)b, (DWORD)n, NULL, 0, &r, NULL); }
static char Out[MAX_PATH], Summary[2 * MAX_PATH], Names[8000]; static int Seconds = 40, Every = 10, Most = 14, Good, Bad, Failures, Checks;
/* Closed each time: the size of an open file is not visible from outside */
static void Keep(const char *b) { FILE *f = Summary[0] ? fopen(Summary, "a") : NULL; ToRam(b, strlen(b)); if (f) { fputs(b, f); fclose(f); } }
static void Say(const char *f, ...) { va_list a; char b[900]; va_start(a, f); _vsnprintf(b, sizeof(b) - 1, f, a); b[sizeof(b) - 1] = 0; va_end(a); printf("%s", b); fflush(NULL); Keep(b); }

/* Lines of a test's output that say something, not more than Most of them and not more than Same from one line of its source */
static void Extract(const char *Text, int Most, int Same)
{
    static struct { DWORD Place; int Count; } Seen[1000]; const char *e, *m, *c; int n = 0, i, k = 0;
    for (; *Text && n < Most; Text = *e ? e + 1 : e)
    {
        e = strchr(Text, '\n'); if (!e) e = Text + strlen(Text);
        if (e - Text <= 3 || !strncmp(Text, "[debug]", 7)) continue;
        if (Same && (m = strstr(Text, ": Test ")) && m < e)
        {
            DWORD Place = 5381; for (c = Text; c < m; ++c) Place = Place * 33 + *c;
            for (i = 0; i < k && Seen[i].Place != Place; ++i) ;
            if (i == k && k < 1000) { Seen[k].Place = Place; Seen[k++].Count = 0; }
            if (i < k && Seen[i].Count++ >= Same) continue;
        }
        ToRam("  | ", 4); ToRam(Text, min(e - Text, 400)); ToRam("\n", 1); ++n;
    }
}
/* A small picture of the panel as text: runs of (length, 565 colour) in base64 */
static int Screen(const char *Size)
{
    static const char Digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; int w, h, Step, i, n = 0, k = 0; RAMLOG_SCREEN s; DWORD r, *p; unsigned char *o; char Line[100];
    if (sscanf(Size, "%dx%d/%d", &w, &h, &Step) != 3) return 1;
    s.Step = Step; s.Width = w / Step; s.Height = h / Step; n = s.Width * s.Height; p = malloc(n * 4); o = malloc(n * 3 + 3);
    if (!DeviceIoControl(Ram, IOCTL_RAMLOG_SCREEN, &s, sizeof(s), p, n * 4, &r, NULL)) { Say("no picture of the screen: %lu\n", GetLastError()); return 1; }
    for (i = 0; i < n; ) { unsigned short c = (unsigned short)((p[i] >> 8 & 0xf800) | (p[i] >> 5 & 0x7e0) | (p[i] >> 3 & 0x1f)); int l = 1; while (l < 255 && i + l < n && (unsigned short)((p[i + l] >> 8 & 0xf800) | (p[i + l] >> 5 & 0x7e0) | (p[i + l] >> 3 & 0x1f)) == c) ++l; o[k++] = (unsigned char)l; o[k++] = (unsigned char)c; o[k++] = (unsigned char)(c >> 8); i += l; }
    sprintf(Line, "SCREEN %lux%lu %d\n", s.Width, s.Height, k); ToRam(Line, strlen(Line));
    for (i = 0, n = 0; i < k; i += 3) { unsigned v = o[i] << 16 | o[i + 1] << 8 | o[i + 2]; Line[n++] = Digits[v >> 18]; Line[n++] = Digits[v >> 12 & 63]; Line[n++] = Digits[v >> 6 & 63]; Line[n++] = Digits[v & 63]; if (n == 96 || i + 3 >= k) { Line[n++] = '\n'; ToRam(Line, n); n = 0; } }
    printf("screen sent, %d bytes\n", k); return 0;
}
static int Adapters(void)
{
    HRESULT (WINAPI *Create)(REFIID, void **) = (void *)GetProcAddress(LoadLibraryA("dxgi.dll"), "CreateDXGIFactory1"); IDXGIFactory1 *f = NULL; IDXGIAdapter1 *a; IDXGIOutput *o; UINT i, k; HRESULT hr;
    PFN_D3D11_CREATE_DEVICE Device = (void *)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDevice");
    if (!Create || FAILED(hr = Create(&IID_IDXGIFactory1, (void **)&f))) { Say("no DXGI factory\n"); return 1; }
    for (i = 0; IDXGIFactory1_EnumAdapters1(f, i, &a) == S_OK; ++i)
    {
        DXGI_ADAPTER_DESC1 d; D3D_FEATURE_LEVEL l = 0; ID3D11Device *v = NULL;
        IDXGIAdapter1_GetDesc1(a, &d); for (k = 0; IDXGIAdapter1_EnumOutputs(a, k, &o) == S_OK; ++k) IDXGIOutput_Release(o);
        hr = Device ? Device((IDXGIAdapter *)a, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &v, &l, NULL) : E_NOTIMPL;
        Say("adapter %u: %ls, vendor %x, device %x, flags %x, memory %lu + %lu + %lu MB, outputs %u, D3D11 device %lx level %x\n", i, d.Description, d.VendorId, d.DeviceId, d.Flags,
            (ULONG)(d.DedicatedVideoMemory >> 20), (ULONG)(d.DedicatedSystemMemory >> 20), (ULONG)(d.SharedSystemMemory >> 20), k, hr, l);
        if (v) ID3D11Device_Release(v);
        IDXGIAdapter1_Release(a);
    }
    IDXGIFactory1_Release(f); return 0;
}
static int Zone(const char *File) { static char b[0x100000]; DWORD r = 0; FILE *f; if (!DeviceIoControl(Ram, IOCTL_RAMLOG_READ, NULL, 0, b, sizeof(b), &r, NULL)) { printf("cannot read the log: %lu\n", GetLastError()); return 1; } f = fopen(File, "wb"); if (!f) return 1; fwrite(b, 1, r, f); fclose(f); return 0; }

/* Every 5 seconds: how often the GPU was at each clock, its restarts and the free memory */
static int Monitor(int Seconds)
{
    HANDLE Device = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD Start = GetTickCount(), r; int i, k, n;

    while (GetTickCount() - Start < (DWORD)Seconds * 1000)
    {
        ULONG Clock[8] = { 0 }, Times[8] = { 0 }; ULONGLONG Least = ~0ull, Commit = ~0ull; QCOM_ADRENO_QUERY q = { 0 }; char b[300]; MEMORYSTATUSEX m;
        for (i = 0; i < 50; ++i, Sleep(100))
        {
            m.dwLength = sizeof(m); if (GlobalMemoryStatusEx(&m)) { if (m.ullAvailPhys < Least) Least = m.ullAvailPhys; if (m.ullAvailPageFile < Commit) Commit = m.ullAvailPageFile; }
            if (Device == INVALID_HANDLE_VALUE || !DeviceIoControl(Device, IOCTL_QCOM_ADRENO_QUERY, &q, 0, &q, sizeof(q), &r, NULL)) continue;
            for (k = 0; k < 7 && Clock[k] && Clock[k] != q.CurrentFrequency; ++k) ; Clock[k] = q.CurrentFrequency; ++Times[k];
        }
        for (n = sprintf(b, "[monitor] GPU"), k = 0; k < 8; ++k) if (Times[k]) n += sprintf(b + n, " %lu MHz: %lu%%", Clock[k] / 1000000, Times[k] * 2);
        Say("%s, %lu restarts, %lu faults, least free memory %lu MB, commit %lu MB\n", b, q.Restarts, q.Faults, (ULONG)(Least >> 20), (ULONG)(Commit >> 20));
    }
    return 0;
}

struct Module { ULONG_PTR Base, Size; char Name[40]; };
struct Child { HANDLE Process, Log; DWORD Main; ULONG_PTR Seen[12]; int Breaks, Lines; struct Module Modules[200]; int Count; BOOL Show; char Where[200]; };
/* Everything about a child goes to its output file, in watch mode also to the screen */
static void Note(struct Child *c, const char *f, ...) { va_list a; char b[900]; DWORD n; va_start(a, f); _vsnprintf(b, sizeof(b) - 1, f, a); b[sizeof(b) - 1] = 0; va_end(a); if (c->Log) WriteFile(c->Log, b, (DWORD)strlen(b), &n, NULL); if (c->Show) Say("%s", b); }
static BOOL Peek(struct Child *c, ULONG_PTR a, void *p, SIZE_T n) { SIZE_T r; return ReadProcessMemory(c->Process, (void *)a, p, n, &r) && r == n; }
static void AddModule(struct Child *c, ULONG_PTR Base, const char *Name)
{
    struct Module *m = &c->Modules[c->Count]; IMAGE_DOS_HEADER d; IMAGE_NT_HEADERS64 n; IMAGE_EXPORT_DIRECTORY e; DWORD Rva;
    if (c->Count == 200 || !Peek(c, Base, &d, sizeof(d)) || !Peek(c, Base + d.e_lfanew, &n, sizeof(n))) return;
    m->Base = Base; m->Size = n.OptionalHeader.SizeOfImage; lstrcpynA(m->Name, Name, sizeof(m->Name)); Rva = n.OptionalHeader.DataDirectory[0].VirtualAddress;
    if (!Name[0] && Rva && Peek(c, Base + Rva, &e, sizeof(e))) { if (!Peek(c, Base + e.Name, m->Name, sizeof(m->Name) - 1)) Peek(c, Base + e.Name, m->Name, 8); m->Name[sizeof(m->Name) - 1] = 0; }
    ++c->Count;
}
static void DropModule(struct Child *c, ULONG_PTR Base) { int i; for (i = 0; i < c->Count; ++i) if (c->Modules[i].Base == Base) { c->Modules[i] = c->Modules[--c->Count]; return; } }
static const char *Place(struct Child *c, ULONG_PTR a, char *b) { int i; for (i = 0; i < c->Count; ++i) if (a - c->Modules[i].Base < c->Modules[i].Size) { sprintf(b, "%s+%lx", c->Modules[i].Name, (ULONG)(a - c->Modules[i].Base)); return b; } sprintf(b, "%p", (void *)a); return b; }
static void Stack(struct Child *c, DWORD ThreadId)
{
    HANDLE t = OpenThread(THREAD_ALL_ACCESS, FALSE, ThreadId); CONTEXT x; ULONG_PTR f[2]; char b[80]; int i; ZeroMemory(&x, sizeof(x)); x.ContextFlags = CONTEXT_FULL;
    if (!t || !GetThreadContext(t, &x)) { Note(c, "  no thread context: %lu\n", GetLastError()); if (t) CloseHandle(t); return; }
    lstrcpynA(c->Where, Place(c, x.Pc, b), 60); Note(c, "STACK: %s", b); Note(c, " %s", Place(c, x.Lr, b));
    for (i = 0, f[0] = x.Fp; i < 24 && f[0] && !(f[0] & 7) && Peek(c, f[0], f, sizeof(f)) && f[1]; ++i) { Note(c, " %s", Place(c, f[1], b)); if (strlen(c->Where) < 150) { strcat(c->Where, " "); strcat(c->Where, b); } }
    /* Not every function keeps a frame: everything on the stack that follows a call instruction */
    { static ULONG_PTR w[1024]; DWORD Op; SIZE_T r; int k, n = 0; Note(c, "\nRAW:"); if (ReadProcessMemory(c->Process, (void *)x.Sp, w, sizeof(w), &r)) for (k = 0; k < (int)(r / 8) && n < 40; ++k) for (i = 0; i < c->Count; ++i) if (w[k] - c->Modules[i].Base < c->Modules[i].Size && !(w[k] & 3)) { if (Peek(c, w[k] - 4, &Op, 4) && ((Op & 0xfc000000) == 0x94000000 || (Op & 0xfffffc1f) == 0xd63f0000)) { ++n; Note(c, " %s", Place(c, w[k], b)); } break; } }
    Note(c, "\n  x0 %llx x1 %llx x2 %llx x3 %llx x8 %llx x9 %llx x19 %llx x20 %llx\n", x.X[0], x.X[1], x.X[2], x.X[3], x.X[8], x.X[9], x.X[19], x.X[20]); CloseHandle(t);
}
/* Serves the debug events until the process ends, or the time is over; returns the exit code, 0xdead after the time */
static DWORD Serve(struct Child *c, DWORD ProcessId, DWORD Limit)
{
    DWORD Start = GetTickCount(); BOOL Attached = FALSE, Stopped = FALSE;
    for (;;)
    {
        DEBUG_EVENT e; DWORD How = DBG_CONTINUE; char b[80];
        if (GetTickCount() - Start > Limit && !Stopped)
        {
            HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 t = { sizeof(t) }; BOOL m; int n = 0;
            Stopped = TRUE; Note(c, "\nSTOPPED after %lu ms, its threads:\n", Limit);
            for (m = Thread32First(s, &t); m && n < 12; m = Thread32Next(s, &t)) if (t.th32OwnerProcessID == ProcessId) { char Main[200]; ++n; Note(c, "%sTHREAD %lx\n", t.th32ThreadID == c->Main ? "MAIN " : "", t.th32ThreadID); lstrcpynA(Main, c->Where, 200); Stack(c, t.th32ThreadID); if (c->Main && t.th32ThreadID != c->Main) lstrcpynA(c->Where, Main, 200); }
            CloseHandle(s); TerminateProcess(c->Process, 0xdead);
        }
        if (GetTickCount() - Start > Limit + 8000) return 0xdead;
        if (!WaitForDebugEvent(&e, 100)) continue;
        switch (e.dwDebugEventCode)
        {
        case CREATE_PROCESS_DEBUG_EVENT: c->Main = e.dwThreadId; AddModule(c, (ULONG_PTR)e.u.CreateProcessInfo.lpBaseOfImage, "exe"); CloseHandle(e.u.CreateProcessInfo.hFile); break;
        case LOAD_DLL_DEBUG_EVENT: AddModule(c, (ULONG_PTR)e.u.LoadDll.lpBaseOfDll, ""); CloseHandle(e.u.LoadDll.hFile); break;
        case UNLOAD_DLL_DEBUG_EVENT: DropModule(c, (ULONG_PTR)e.u.UnloadDll.lpBaseOfDll); break;
        case OUTPUT_DEBUG_STRING_EVENT:
        {
            char s[600]; WORD n = min(e.u.DebugString.nDebugStringLength, sizeof(s) - 1); ZeroMemory(s, sizeof(s));
            size_t l; if (e.u.DebugString.fUnicode) { WCHAR u[600]; int k; ZeroMemory(u, sizeof(u)); n = min(e.u.DebugString.nDebugStringLength, 599); if (!Peek(c, (ULONG_PTR)e.u.DebugString.lpDebugStringData, u, n * 2)) break; for (k = 0; k < n; ++k) s[k] = u[k] < 128 ? (char)u[k] : '?'; } else if (!Peek(c, (ULONG_PTR)e.u.DebugString.lpDebugStringData, s, n)) break;
            l = strlen(s); if (++c->Lines <= 300) Note(c, "[debug] %s%s", s, l && s[l - 1] == '\n' ? "" : "\n");
            break;
        }
        case EXCEPTION_DEBUG_EVENT:
        {
            EXCEPTION_RECORD *r = &e.u.Exception.ExceptionRecord;
            if (r->ExceptionCode == EXCEPTION_BREAKPOINT)
            {
                /* A failed check that would go on without a debugger; each place is reported once */
                ULONG_PTR From = 0; CONTEXT x; HANDLE t; int k; if (!Attached) { Attached = TRUE; break; }
                if ((t = OpenThread(THREAD_ALL_ACCESS, FALSE, e.dwThreadId))) { static ULONG_PTR w[64]; x.ContextFlags = CONTEXT_FULL; if (GetThreadContext(t, &x) && Peek(c, x.Sp, w, sizeof(w))) for (k = 0; k < 64; ++k) From = From * 31 + (w[k] - c->Modules[0].Base < 1u << 30 || Place(c, w[k], b)[0] > '9' ? w[k] : 0); CloseHandle(t); }
                for (k = 0; k < c->Breaks && c->Seen[k] != From; ++k) ; if (k < c->Breaks || c->Breaks == 12) break;
                c->Seen[c->Breaks++] = From; Note(c, "\nBREAK: %s\n", Place(c, (ULONG_PTR)r->ExceptionAddress, b)); Stack(c, e.dwThreadId); break;
            }
            /* Closing a wrong handle only counts under a debugger */
            if (r->ExceptionCode == 0xc0000008) break;
            How = DBG_EXCEPTION_NOT_HANDLED; if (e.u.Exception.dwFirstChance || Stopped) break;
            Note(c, "\nCRASH: %lx at %s, %s %llx\n", r->ExceptionCode, Place(c, (ULONG_PTR)r->ExceptionAddress, b), r->NumberParameters > 1 ? r->ExceptionInformation[0] == 1 ? "writing" : r->ExceptionInformation[0] ? "running" : "reading" : "", r->NumberParameters > 1 ? (ULONGLONG)r->ExceptionInformation[1] : 0);
            /* Is the memory gone, or was it only away for a moment? */
            if (r->NumberParameters > 1) { MEMORY_BASIC_INFORMATION m; ULONG_PTR v; ZeroMemory(&m, sizeof(m)); VirtualQueryEx(c->Process, (void *)r->ExceptionInformation[1], &m, sizeof(m)); Note(c, "MEMORY: base %p size %llx state %lx protect %lx type %lx, %s\n", m.BaseAddress, (ULONGLONG)m.RegionSize, m.State, m.Protect, m.Type, Peek(c, r->ExceptionInformation[1] & ~7, &v, 8) ? "readable now" : "not readable"); }
            Stack(c, e.dwThreadId); TerminateProcess(c->Process, r->ExceptionCode); break;
        }
        case EXIT_PROCESS_DEBUG_EVENT:
            if (e.u.ExitProcess.dwExitCode == 3) { Note(c, "\nABORTED\n"); Stack(c, e.dwThreadId); }
            ContinueDebugEvent(e.dwProcessId, e.dwThreadId, DBG_CONTINUE); return Stopped ? 0xdead : e.u.ExitProcess.dwExitCode;
        }
        ContinueDebugEvent(e.dwProcessId, e.dwThreadId, How);
    }
}
/* The output goes to a file, so a test that dies or hangs still leaves what it printed */
static DWORD Run(const char *Command, const char *File, DWORD *Milliseconds, char *Where)
{
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE }; STARTUPINFOA si = { sizeof(si) }; PROCESS_INFORMATION pi; char b[600]; DWORD Code = 0xffffffff, t = GetTickCount(); static struct Child c;
    HANDLE f = CreateFileA(File, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, 0, NULL), n = CreateFileA("NUL", GENERIC_READ, 0, &sa, OPEN_EXISTING, 0, NULL);
    ZeroMemory(&c, sizeof(c)); lstrcpynA(b, Command, sizeof(b)); si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = n; si.hStdOutput = si.hStdError = f;
    /* The notes need a file object of their own: a thread frozen by a debug event may hold the lock of the shared one */
    c.Log = CreateFileA(File, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (c.Log == INVALID_HANDLE_VALUE) c.Log = NULL;
    if (CreateProcessA(NULL, b, NULL, NULL, TRUE, DEBUG_ONLY_THIS_PROCESS, NULL, NULL, &si, &pi)) { c.Process = pi.hProcess; Code = Serve(&c, pi.dwProcessId, Seconds * 1000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    else Note(&c, "cannot start %s: %lu\n", Command, GetLastError());
    if (Where) lstrcpynA(Where, c.Where, 200);
    if (c.Log) CloseHandle(c.Log);
    CloseHandle(f); CloseHandle(n); *Milliseconds = GetTickCount() - t; return Code;
}
static char *Load(const char *File) { FILE *f = fopen(File, "rb"); char *b; long n; if (!f) return NULL; fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); b = malloc(n + 1); n = (long)fread(b, 1, n, f); b[n] = 0; fclose(f); return b; }
static DWORD Find(const char *Name, DWORD Not) { HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 p = { sizeof(p) }; BOOL m; DWORD Id = 0; for (m = Process32First(s, &p); m && !Id; m = Process32Next(s, &p)) if (!lstrcmpiA(p.szExeFile, Name) && p.th32ProcessID != Not) Id = p.th32ProcessID; CloseHandle(s); return Id; }
/* Where every thread of a running program is right now; the program goes on */
static int Threads(const char *Name)
{
    static struct Child c; DWORD Id = 0, n = 0; HANDLE s; MODULEENTRY32 m = { sizeof(m) }; THREADENTRY32 t = { sizeof(t) }; BOOL b;
    while ((Id = Find(Name, Id)) && !n)
    {
        ZeroMemory(&c, sizeof(c)); c.Show = TRUE; c.Process = OpenProcess(PROCESS_ALL_ACCESS, FALSE, Id);
        if (!c.Process) { Say("%s (%lu): cannot open, error %lu\n", Name, Id, GetLastError()); return 1; }
        s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, Id); if (s == INVALID_HANDLE_VALUE) Say("no module list: %lu\n", GetLastError());
        for (b = Module32First(s, &m); b; b = Module32Next(s, &m)) AddModule(&c, (ULONG_PTR)m.modBaseAddr, c.Count ? m.szModule : "exe");
        CloseHandle(s); s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); Say("%s: process %lu, %d modules\n", Name, Id, c.Count);
        for (b = Thread32First(s, &t); b && n < 24; b = Thread32Next(s, &t)) if (t.th32OwnerProcessID == Id) { ++n; Note(&c, "THREAD %lx\n", t.th32ThreadID); Stack(&c, t.th32ThreadID); }
        CloseHandle(s); CloseHandle(c.Process);
    }
    if (!n) Say("%s is not running\n", Name);
    return 0;
}
static int Watch(const char *Name)
{
    static struct Child c; DWORD Start = GetTickCount(), Id, Last = 0, Code; DebugSetProcessKillOnExit(FALSE);
    while (GetTickCount() - Start < (DWORD)Seconds * 1000)
    {
        if (!(Id = Find(Name, Last))) { Sleep(5); continue; }
        Last = Id; ZeroMemory(&c, sizeof(c)); c.Show = TRUE; c.Process = OpenProcess(PROCESS_ALL_ACCESS, FALSE, Id);
        if (!c.Process || !DebugActiveProcess(Id)) { Say("%s (%lu): cannot attach, error %lu\n", Name, Id, GetLastError()); DebugActiveProcessStop(Id); continue; }
        DebugSetProcessKillOnExit(FALSE); Say("%s: following process %lu\n", Name, Id); Code = Serve(&c, Id, Seconds * 1000 - (GetTickCount() - Start)); Say("%s: process %lu ended with %lx\n", Name, Id, Code); CloseHandle(c.Process);
    }
    return 0;
}
/* The result of one test from what it printed */
static void Judge(int Short, const char *Name, const char *Line, DWORD Code, const char *File, DWORD Took, const char *Where)
{
    char *Text = Load(File), *End, *p; int Executed = 0, Todo = 0, Failed = 0, Skipped = 0; const char *First = "";
    End = NULL; if (Text) for (p = Text; (p = strstr(p, " tests executed (")); ++p) End = p;
    /* A child process of the test may have printed a result before the test itself crashed */
    if (End && strstr(End, "\nCRASH: ")) End = NULL;
    if (End) { while (End > Text && End[-1] >= '0' && End[-1] <= '9') --End; sscanf(End, "%d tests executed (%d marked as todo, %d failure", &Executed, &Todo, &Failed); if ((p = strstr(End, "), "))) Skipped = atoi(p + 3); }
    if (Text && (Failed || !End || Code == 0xdead)) Extract(Text, Most, !strcmp(Line, "alone") ? 2 : 0);
    if (Text && (p = strstr(Text, "Test failed: "))) { First = p + 13; p = strpbrk(p, "\r\n"); if (p) *p = 0; }
    Checks += Executed; Failures += Failed;
    if (Code == 0xdead) { ++Bad; Say("%.*s %s: STOPPED after %d s. %.90s | %s\n", Short, Name, Line, Seconds, First, Where); }
    else if (!End) { ++Bad; Say("%.*s %s: CRASHED (%lx) %s %.90s\n", Short, Name, Line, Code, Where, First); }
    else if (Failed) { ++Bad; Say("%.*s %s: %d of %d FAILED (%.1f s). %.90s\n", Short, Name, Line, Failed, Executed, Took / 1000.0, First); }
    else { char b[200]; ++Good; sprintf(b, "%.*s %s: %d ok, %d skipped, %.1f s\n", Short, Name, Line, Executed, Skipped, Took / 1000.0); Keep(b); }
    if ((Code == 0xdead || !End || Failed) && strlen(Names) < sizeof(Names) - 200) sprintf(Names + strlen(Names), "%s%.*s %s %d", Names[0] ? ", " : "", Short, Name, Line, Code == 0xdead ? -1 : End ? Failed : -2);
    free(Text);
}
int main(int argc, char **argv)
{
    const char *Only = NULL, *Follow = NULL, *Single = NULL; int i, Part = 1, Parts = 1, Number = 0; char File[2 * MAX_PATH], Command[2 * MAX_PATH]; DWORD Took;
    GetTempPathA(sizeof(Out), Out);
    Ram = CreateFileA("\\\\.\\RamLog", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    for (i = 1; i + 1 < argc && argv[i][0] == '-'; i += 2)
        if (!strcmp(argv[i], "-o")) lstrcpynA(Out, argv[i + 1], sizeof(Out)); else if (!strcmp(argv[i], "-t")) Seconds = atoi(argv[i + 1]); else if (!strcmp(argv[i], "-only")) Only = argv[i + 1]; else if (!strcmp(argv[i], "-every")) Every = atoi(argv[i + 1]); else if (!strcmp(argv[i], "-lines")) Most = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "-part")) sscanf(argv[i + 1], "%d/%d", &Part, &Parts); else if (!strcmp(argv[i], "-watch")) Follow = argv[i + 1]; else if (!strcmp(argv[i], "-run")) Single = argv[i + 1];
        else if (!strcmp(argv[i], "-screen")) return Screen(argv[i + 1]); else if (!strcmp(argv[i], "-say")) { Say("%s\n", argv[i + 1]); return 0; } else if (!strcmp(argv[i], "-zone")) return Zone(argv[i + 1]);
        else if (!strcmp(argv[i], "-adapters")) return Adapters();
        else if (!strcmp(argv[i], "-threads")) return Threads(argv[i + 1]);
        else if (!strcmp(argv[i], "-monitor")) return Monitor(atoi(argv[i + 1]));
        else if (!strcmp(argv[i], "-screens")) { DWORD Start = GetTickCount(); while (GetTickCount() - Start < (DWORD)Seconds * 1000) { Screen(argv[i + 1]); Sleep(Every * 1000); } return 0; }
        else if (!strcmp(argv[i], "-restart")) { DWORD r; return !DeviceIoControl(Ram, IOCTL_RAMLOG_RESTART, NULL, 0, NULL, 0, &r, NULL); }
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    if (Parts > 1) sprintf(File, "%s\\sum%d.txt", Out, Part); else sprintf(File, "%s\\%s.txt", Out, Follow ? "watch" : "summary");
    strcpy(Summary, File); if (Follow) return Watch(Follow);
    if (Single) { char Where[200], *Text; DWORD Code; sprintf(File, "%s\\run.txt", Out); Code = Run(Single, File, &Took, Where); if ((Text = Load(File))) { printf("%s", Text); Extract(Text, 400, 0); } Say("ended with %lx after %.1f s %s\n", Code, Took / 1000.0, Where); return Code; }
    for (; i < argc; ++i)
    {
        int Short; char Name[100], *List, *Line; const char *Base = strrchr(argv[i], '\\'); lstrcpynA(Name, Base ? Base + 1 : argv[i], sizeof(Name)); if (strchr(Name, '.')) *strchr(Name, '.') = 0;
        Short = (int)(strstr(Name, "_apitest") ? strstr(Name, "_apitest") - Name : strlen(Name));
        char Where[200]; DWORD Code;
        sprintf(File, "%s\\%s%d.txt", Out, Name, Part); Code = Run(argv[i], File, &Took, Where); List = Load(File);
        /* A program with one test runs it at once instead of listing it */
        if (!List || !(Line = strstr(List, "Valid test names:"))) { free(List); Judge(Short, Name, "alone", Code, File, Took, Where); continue; }
        for (Line = strtok(Line, "\r\n"); (Line = strtok(NULL, "\r\n")); )
        {
            DWORD Code; char Where[200];
            while (*Line == ' ') ++Line; if (!*Line || strchr(Line, ' ') || (Only && !strstr(Line, Only)) || Number++ % Parts != Part - 1) continue;
            sprintf(File, "%s\\%.*s_%s.txt", Out, Short, Name, Line); sprintf(Command, "%s %s", argv[i], Line);
            Code = Run(Command, File, &Took, Where); Judge(Short, Name, Line, Code, File, Took, Where);
        }
        free(List);
    }
    /* Once more at the end, since pictures can overwrite the beginning of the log: number of failures, -1 stopped, -2 crashed */
    for (Took = 0; Took < strlen(Names); ) { DWORD n = strlen(Names + Took); if (n > 700) for (n = 700; Names[Took + n - 1] != ' ' || Names[Took + n - 2] != ','; ) --n; Say("BAD: %.*s\n", (int)n, Names + Took); Took += n; }
    Say("ALL DONE: %d tests good, %d bad; %d checks, %d failed\n", Good, Bad, Checks, Failures);
    return Bad;
}
