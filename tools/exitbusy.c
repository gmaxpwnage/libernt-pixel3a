/* does a program end while the GPU still has its work queued? exitbusy.exe [runs] [clear|compute] [signals]
 * The child queues 16 clears or dispatches with a fence signal behind each and terminates itself; meant for a slow GPU
 * (emulator: SLOW=300000). "compute" is the work of LiberNT's own test exit_busy */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <initguid.h>
#include <d3d11_4.h>
#include <d3dcompiler.h>
#include <stdio.h>

static const char Shader[] =
    "RWStructuredBuffer<uint> Values : register(u0);\n"
    "[numthreads(64, 1, 1)] void main(uint3 Id : SV_DispatchThreadID)\n"
    "{\n"
    "    uint Value = Id.x + Id.y * 64;\n"
    "    [loop] for (uint Step = 0; Step < 400000; ++Step) Value = Value * 1664525 + 1013904223;\n"
    "    Values[Id.x] = Value;\n"
    "}\n";

/* What the stand-in GPU of the emulator noted */
static void Notes(void)
{
    static char Text[0x8000];
    HANDLE Gpu = CreateFileW(L"\\\\.\\QcomAdreno", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD Length = 0;

    if (Gpu == INVALID_HANDLE_VALUE) return;
    if (DeviceIoControl(Gpu, CTL_CODE(FILE_DEVICE_VIDEO, 0x9f0, METHOD_BUFFERED, FILE_ANY_ACCESS), NULL, 0, Text, sizeof(Text) - 1, &Length, NULL)) printf("%.*s", (int)Length, Text);
    CloseHandle(Gpu);
}

static BOOL Create(ID3D11Device **Device, ID3D11DeviceContext **Context)
{
    static const D3D_FEATURE_LEVEL Level = D3D_FEATURE_LEVEL_11_0;
    PFN_D3D11_CREATE_DEVICE Function = (PFN_D3D11_CREATE_DEVICE)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDevice");
    HRESULT hr = Function ? Function(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &Level, 1, D3D11_SDK_VERSION, Device, NULL, Context) : E_FAIL;

    if (FAILED(hr)) printf("no device: %lx\n", hr);
    return SUCCEEDED(hr);
}

static int Child(BOOL Compute, UINT Signals)
{
    static const FLOAT Colour[4] = { 1, 0, 0, 1 };
    D3D11_TEXTURE2D_DESC Desc = { 64, 64, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET };
    D3D11_BUFFER_DESC BufferDesc = { 64 * sizeof(UINT), D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0,
                                     D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, sizeof(UINT) };
    ID3D11RenderTargetView *View;
    ID3D11UnorderedAccessView *Uav;
    ID3D11DeviceContext4 *Context4;
    ID3D11DeviceContext *Context;
    ID3D11ComputeShader *Program;
    ID3D11Texture2D *Texture;
    ID3D11Device5 *Device5;
    ID3D11Device *Device;
    ID3D11Buffer *Buffer;
    ID3D11Fence *Fence;
    ID3DBlob *Code;
    DWORD Start = GetTickCount(), Ready, Now, Draw = 0, Signal = 0, Flush = 0, First = 0, Took;
    HRESULT Hr;
    UINT i;

    if (!Create(&Device, &Context)) return 2;
    if (FAILED(ID3D11Device_QueryInterface(Device, &IID_ID3D11Device5, (void **)&Device5)) ||
        FAILED(ID3D11DeviceContext_QueryInterface(Context, &IID_ID3D11DeviceContext4, (void **)&Context4)) ||
        FAILED(ID3D11Device_CreateTexture2D(Device, &Desc, NULL, &Texture)) ||
        FAILED(ID3D11Device_CreateRenderTargetView(Device, (ID3D11Resource *)Texture, NULL, &View)) ||
        FAILED(ID3D11Device5_CreateFence(Device5, 0, D3D11_FENCE_FLAG_NONE, &IID_ID3D11Fence, (void **)&Fence))) return 3;
    if (Compute)
    {
        pD3DCompile Function = (pD3DCompile)GetProcAddress(LoadLibraryA("d3dcompiler_47.dll"), "D3DCompile");

        if (!Function || FAILED(Function(Shader, sizeof(Shader) - 1, NULL, NULL, NULL, "main", "cs_5_0", 0, 0, &Code, NULL)) ||
            FAILED(ID3D11Device_CreateComputeShader(Device, ID3D10Blob_GetBufferPointer(Code), ID3D10Blob_GetBufferSize(Code), NULL, &Program)) ||
            FAILED(ID3D11Device_CreateBuffer(Device, &BufferDesc, NULL, &Buffer)) ||
            FAILED(ID3D11Device_CreateUnorderedAccessView(Device, (ID3D11Resource *)Buffer, NULL, &Uav))) return 4;
        ID3D11DeviceContext_CSSetShader(Context, Program, NULL, 0);
        ID3D11DeviceContext_CSSetUnorderedAccessViews(Context, 0, 1, &Uav, NULL);
    }
    Ready = GetTickCount();
    for (i = 1; i <= Signals; ++i)
    {
        Now = GetTickCount();
        if (Compute) ID3D11DeviceContext_Dispatch(Context, 1, 512, 1);
        else ID3D11DeviceContext_ClearRenderTargetView(Context, View, Colour);
        Draw += GetTickCount() - Now; Now = GetTickCount();
        if (FAILED(Hr = ID3D11DeviceContext4_Signal(Context4, Fence, i)))
        {
            printf("  child: signal %u failed: %lx, device %lx\n", i, Hr, ID3D11Device_GetDeviceRemovedReason(Device));
            fflush(NULL);
            return 6;
        }
        Signal += Took = GetTickCount() - Now;
        if (Took > 40) printf("  child: signal %u took %lu ms, %u reached\n", i, Took, (UINT)ID3D11Fence_GetCompletedValue(Fence));
        Now = GetTickCount();
        ID3D11DeviceContext_Flush(Context);
        Flush += Took = GetTickCount() - Now;
        if (Took > 40) printf("  child: flush %u took %lu ms, %u reached\n", i, Took, (UINT)ID3D11Fence_GetCompletedValue(Fence));
        if (i == 1) First = GetTickCount() - Ready;
        if (Signals < 5) printf("  child: signal %u queued at %lu, %u reached\n", i, GetTickCount(), (UINT)ID3D11Fence_GetCompletedValue(Fence));
    }
    for (i = 1; Signals < 5 && i <= Signals; ++i)
    {
        HANDLE Event = CreateEventW(NULL, FALSE, FALSE, NULL);

        ID3D11Fence_SetEventOnCompletion(Fence, i, Event);
        WaitForSingleObject(Event, 20000);
        printf("  child: signal %u reached at %lu\n", i, GetTickCount());
    }
    Now = GetTickCount();
    printf("  child: ready in %lu ms, queued in %lu ms (first %lu, work %lu, signals %lu, flushes %lu), %u of %u signalled\n", Ready - Start,
           Now - Ready, First, Draw, Signal, Flush, (UINT)ID3D11Fence_GetCompletedValue(Fence), Signals);
    fflush(NULL);
    return ID3D11Device_GetDeviceRemovedReason(Device) == S_OK ? 21 : 5;
}

int main(int argc, char **argv)
{
    int Runs = argc > 1 && atoi(argv[1]) ? atoi(argv[1]) : 8, Run, Bad = 0;
    BOOL Compute = argc > 2 && !strcmp(argv[2], "compute");
    ID3D11DeviceContext *Context;
    ID3D11Device *Device;
    char Path[MAX_PATH], Command[MAX_PATH + 30];
    int Signals = argc > 3 && atoi(argv[3]) ? atoi(argv[3]) : 16;

    setvbuf(&__iob_func()[1], NULL, _IONBF, 0);
    if (argc > 1 && !strcmp(argv[1], "child")) TerminateProcess(GetCurrentProcess(), Child(Compute, Signals));
    if (!Create(&Device, &Context)) return 1;
    GetModuleFileNameA(NULL, Path, sizeof(Path));
    sprintf(Command, "\"%s\" child %s %d", Path, Compute ? "compute" : "clear", Signals);
    for (Run = 0; Run < Runs; ++Run)
    {
        STARTUPINFOA Startup = { sizeof(Startup) };
        PROCESS_INFORMATION Info;
        DWORD Start = GetTickCount(), Code = 0;

        if (!CreateProcessA(NULL, Command, NULL, NULL, TRUE, 0, NULL, NULL, &Startup, &Info)) return printf("CreateProcess: %lu\n", GetLastError()), 1;
        if (WaitForSingleObject(Info.hProcess, 45000)) { printf("run %d: still there after 45 s\n", Run); return 1; }
        GetExitCodeProcess(Info.hProcess, &Code);
        printf("run %d: ended with %lu after %lu ms, this device %lx\n", Run, Code, GetTickCount() - Start, ID3D11Device_GetDeviceRemovedReason(Device));
        Notes();
        Bad += Code != 21 || ID3D11Device_GetDeviceRemovedReason(Device) != S_OK;
        CloseHandle(Info.hThread); CloseHandle(Info.hProcess);
    }
    printf("%d of %d runs bad\n", Bad, Runs);
    return Bad;
}
