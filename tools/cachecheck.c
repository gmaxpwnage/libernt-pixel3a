/* Check of Mesa's shader cache: cachecheck.exe [runs]. Every run is a program of its own that compiles the same
 * shaders; with MESA_SHADER_CACHE_SHOW_STATS set the driver tells at its end how many it found on disk */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <stdlib.h>

#define SHADERS 24

static const char Source[] =
    "RWStructuredBuffer<uint> Values : register(u0);\n"
    "[numthreads(64, 1, 1)] void main(uint3 Id : SV_DispatchThreadID)\n"
    "{\n"
    "    uint Value = Id.x + SEED;\n"
    "    [unroll] for (uint Step = 0; Step < 40; ++Step) { Value = Value * (1664525 + Step) + 1013904223; if (Value & Step) Value ^= Value >> (Step % 13 + 1); }\n"
    "    Values[Id.x] = Value;\n"
    "}\n";

static unsigned Expected(unsigned Id, unsigned Seed)
{
    unsigned Value = Id + Seed, Step;
    for (Step = 0; Step < 40; ++Step) { Value = Value * (1664525 + Step) + 1013904223; if (Value & Step) Value ^= Value >> (Step % 13 + 1); }
    return Value;
}

static int Child(void)
{
    static const D3D_FEATURE_LEVEL Level = D3D_FEATURE_LEVEL_11_0;
    PFN_D3D11_CREATE_DEVICE Create = (PFN_D3D11_CREATE_DEVICE)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDevice");
    pD3DCompile Compile = (pD3DCompile)GetProcAddress(LoadLibraryA("d3dcompiler_47.dll"), "D3DCompile");
    D3D11_BUFFER_DESC Desc = { 256, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, 4 };
    ID3D11Device *Device = NULL;
    ID3D11DeviceContext *Context = NULL;
    ID3D11Buffer *Buffer = NULL, *Staging = NULL;
    ID3D11UnorderedAccessView *View = NULL;
    LARGE_INTEGER Start, End, Frequency;
    LONGLONG Ticks = 0;
    unsigned Index, Id, Wrong = 0;

    if (!Create || !Compile || FAILED(Create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &Level, 1, D3D11_SDK_VERSION, &Device, NULL, &Context))) { printf("no device\n"); return 1; }
    ID3D11Device_CreateBuffer(Device, &Desc, NULL, &Buffer);
    ID3D11Device_CreateUnorderedAccessView(Device, (ID3D11Resource *)Buffer, NULL, &View);
    Desc.Usage = D3D11_USAGE_STAGING; Desc.BindFlags = 0; Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ; Desc.MiscFlags = 0;
    ID3D11Device_CreateBuffer(Device, &Desc, NULL, &Staging);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(Context, 0, 1, &View, NULL);
    QueryPerformanceFrequency(&Frequency);
    for (Index = 0; Index < SHADERS; ++Index)
    {
        char Seed[16];
        D3D_SHADER_MACRO Macro[2] = { { "SEED", Seed }, { NULL, NULL } };
        ID3D10Blob *Code = NULL, *Errors = NULL;
        ID3D11ComputeShader *Shader = NULL;
        D3D11_MAPPED_SUBRESOURCE Map;

        sprintf(Seed, "%u", Index * 77);
        if (FAILED(Compile(Source, sizeof(Source) - 1, NULL, Macro, NULL, "main", "cs_5_0", 0, 0, &Code, &Errors))) { printf("no code\n"); return 1; }
        QueryPerformanceCounter(&Start);
        ID3D11Device_CreateComputeShader(Device, ID3D10Blob_GetBufferPointer(Code), ID3D10Blob_GetBufferSize(Code), NULL, &Shader);
        ID3D11DeviceContext_CSSetShader(Context, Shader, NULL, 0);
        ID3D11DeviceContext_Dispatch(Context, 1, 1, 1);
        ID3D11DeviceContext_Flush(Context);
        QueryPerformanceCounter(&End);
        Ticks += End.QuadPart - Start.QuadPart;
        ID3D11DeviceContext_CopyResource(Context, (ID3D11Resource *)Staging, (ID3D11Resource *)Buffer);
        if (SUCCEEDED(ID3D11DeviceContext_Map(Context, (ID3D11Resource *)Staging, 0, D3D11_MAP_READ, 0, &Map)))
        {
            for (Id = 0; Id < 64; ++Id) Wrong += ((unsigned *)Map.pData)[Id] != Expected(Id, Index * 77);
            ID3D11DeviceContext_Unmap(Context, (ID3D11Resource *)Staging, 0);
        }
        ID3D11DeviceContext_CSSetShader(Context, NULL, NULL, 0);
        ID3D11ComputeShader_Release(Shader);
        ID3D10Blob_Release(Code);
    }
    printf("%d shaders in %I64d us, %u wrong values\n", SHADERS, Ticks * 1000000 / Frequency.QuadPart, Wrong);
    fflush(NULL);
    ID3D11UnorderedAccessView_Release(View);
    ID3D11Buffer_Release(Buffer);
    ID3D11Buffer_Release(Staging);
    ID3D11DeviceContext_ClearState(Context);
    ID3D11DeviceContext_Flush(Context);
    ID3D11DeviceContext_Release(Context);
    Id = ID3D11Device_Release(Device);
    printf("device references left: %u\n", Id);
    return 0;
}

int main(int Count, char **Value)
{
    int Runs = Count > 1 ? atoi(Value[1]) : 3, Run;
    char Self[MAX_PATH];

    if (!Runs) return Child();
    GetModuleFileNameA(NULL, Self, sizeof(Self));
    SetEnvironmentVariableA("MESA_SHADER_CACHE_SHOW_STATS", "true");
    SetEnvironmentVariableA("MESA_LOG", "file");
    for (Run = 1; Run <= Runs; ++Run)
    {
        STARTUPINFOA Info = { sizeof(Info) };
        PROCESS_INFORMATION Process;
        char Line[MAX_PATH + 8];
        DWORD Code = 0;

        printf("run %d\n", Run);
        fflush(NULL);
        sprintf(Line, "\"%s\" 0", Self);
        if (!CreateProcessA(NULL, Line, NULL, NULL, TRUE, 0, NULL, NULL, &Info, &Process)) return 1;
        WaitForSingleObject(Process.hProcess, 60000);
        GetExitCodeProcess(Process.hProcess, &Code);
        printf("ended with %lu\n", Code);
    }
    return 0;
}
