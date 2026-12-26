/* readback.c: looks for old data in pictures that the CPU reads back, and finds the copy that holds it.
 * usage: readback [rounds] */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 96
#define H 80

static ID3D11Device *dev;
static ID3D11DeviceContext *ctx;
static unsigned seed = 1, reports;
static unsigned rnd(unsigned n) { seed = seed * 1664525 + 1013904223; return (seed >> 8) % n; }

static const struct { DXGI_FORMAT f; unsigned bytes; } kinds[] = {
    { DXGI_FORMAT_R8_UNORM, 1 }, { DXGI_FORMAT_B8G8R8A8_UNORM, 4 }, { DXGI_FORMAT_R16G16B16A16_FLOAT, 8 }, { DXGI_FORMAT_R8G8_UNORM, 2 },
};

static ID3D11Texture2D *tex(DXGI_FORMAT f, D3D11_USAGE u, UINT bind, UINT cpu, const D3D11_SUBRESOURCE_DATA *data)
{
    D3D11_TEXTURE2D_DESC d = { W, H, 1, 1, f, { 1, 0 }, u, bind, cpu, 0 };
    ID3D11Texture2D *t = NULL;
    ID3D11Device_CreateTexture2D(dev, &d, data, &t);
    return t;
}

/* counts the wrong bytes against the first pixel most of the picture has */
static unsigned check(const BYTE *p, unsigned pitch, const BYTE *want, unsigned n, unsigned *fx, unsigned *fy, unsigned *runs)
{
    unsigned bad = 0, x, y, last = 0;
    *runs = 0;
    for (y = 0; y < H; y++)
        for (x = 0, last = 0; x < W; x++)
        {
            unsigned wrong = memcmp(p + y * pitch + x * n, want, n) != 0;
            if (wrong && !bad++) { *fx = x; *fy = y; }
            if (wrong && !last) ++*runs;
            last = wrong;
        }
    return bad;
}

static void hex(char *out, const BYTE *p) { int i; for (i = 0; i < 16; i++) sprintf(out + i * 2, "%02x", p[i]); }

static unsigned test(const char *name, unsigned rounds, unsigned mode)
{
    unsigned i, failed = 0;
    LARGE_INTEGER t0, t1, fr;
    static BYTE junk[W * H * 8];
    QueryPerformanceCounter(&t0);
    for (i = 0; i < rounds; i++)
    {
        unsigned k = rnd(ARRAYSIZE(kinds)), n = kinds[k].bytes, x, y, bad, runs;
        float c[4] = { rnd(5) / 4.0f, rnd(5) / 4.0f, rnd(5) / 4.0f, rnd(5) / 4.0f };
        ID3D11Texture2D *out = tex(kinds[k].f, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, NULL), *st = tex(kinds[k].f, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, NULL);
        ID3D11Texture2D *in = NULL;
        ID3D11RenderTargetView *rtv = NULL;
        D3D11_MAPPED_SUBRESOURCE m;
        BYTE want[8];
        if (!out || !st) { printf("no textures\n"); return 1; }
        if (mode & 1)
        {
            D3D11_SUBRESOURCE_DATA d = { junk, W * n, 0 };
            memset(junk, rnd(256), W * H * n);
            in = tex(kinds[k].f, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, &d);
        }
        ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)out, NULL, &rtv);
        ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, c);
        ID3D11DeviceContext_CopyResource(ctx, (ID3D11Resource *)st, (ID3D11Resource *)out);
        if (ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)st, 0, D3D11_MAP_READ, 0, &m) == S_OK)
        {
            const BYTE *p = m.pData;
            /* the value that three of the corners agree on */
            memcpy(want, p, n);
            if (memcmp(p, p + (H - 1) * m.RowPitch, n)) memcpy(want, p + (H / 2) * m.RowPitch + (W / 2) * n, n);
            bad = check(p, m.RowPitch, want, n, &x, &y, &runs);
            if (bad)
            {
                char now[40], later[40], good[40] = "";
                unsigned bad2, bad3 = 0, bad4 = 0, d;
                ID3D11Texture2D *st2;
                failed++;
                hex(now, p + y * m.RowPitch + x * n);
                for (d = 0; d < n; d++) sprintf(good + d * 2, "%02x", want[d]);
                Sleep(3);
                bad2 = check(p, m.RowPitch, want, n, &d, &d, &runs);
                hex(later, p + y * m.RowPitch + x * n);
                d = (unsigned)(ULONG_PTR)(p + y * m.RowPitch + x * n) & 0xffff;
                { unsigned q, r; check(p, m.RowPitch, want, n, &q, &r, &runs); }
                {
                    unsigned pitch = m.RowPitch, q, r, s;
                    ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)st, 0);
                    st2 = tex(kinds[k].f, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, NULL);
                    ID3D11DeviceContext_CopyResource(ctx, (ID3D11Resource *)st2, (ID3D11Resource *)out);
                    if (ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)st2, 0, D3D11_MAP_READ, 0, &m) == S_OK)
                    {
                        bad3 = check(m.pData, m.RowPitch, want, n, &q, &r, &s);
                        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)st2, 0);
                    }
                    ID3D11DeviceContext_CopyResource(ctx, (ID3D11Resource *)st2, (ID3D11Resource *)st);
                    if (ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)st2, 0, D3D11_MAP_READ, 0, &m) == S_OK)
                    {
                        bad4 = check(m.pData, m.RowPitch, want, n, &q, &r, &s);
                        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)st2, 0);
                    }
                    ID3D11Texture2D_Release(st2);
                    if (reports++ < 40)
                        printf("%s round %u, %u bytes, pitch %u: %u pixels in %u runs wrong, first %u,%u (address ..%04x) %s, wanted %s; 3 ms later %u wrong %s; a new copy of the texture: %u; the GPU's view of the buffer: %u\n",
                               name, i, n, pitch, bad, runs, x, y, d, now, good, bad2, later, bad3, bad4);
                }
            }
            else
                ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)st, 0);
        }
        if (mode & 2) Sleep(rnd(4) ? 0 : 5);
        ID3D11RenderTargetView_Release(rtv);
        ID3D11Texture2D_Release(out);
        ID3D11Texture2D_Release(st);
        if (in) ID3D11Texture2D_Release(in);
    }
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&fr);
    printf("%s: %u of %u rounds with old data, %.1f s\n", name, failed, rounds, (double)(t1.QuadPart - t0.QuadPart) / fr.QuadPart);
    fflush(NULL);
    return failed;
}

int main(int argc, char **argv)
{
    unsigned rounds = argc > 1 ? atoi(argv[1]) : 1000, failed;
    D3D_FEATURE_LEVEL l = D3D_FEATURE_LEVEL_11_0;
    PFN_D3D11_CREATE_DEVICE create = (PFN_D3D11_CREATE_DEVICE)(void *)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDevice");
    if (!create || FAILED(create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &l, 1, D3D11_SDK_VERSION, &dev, NULL, &ctx))) { printf("no device\n"); return 1; }
    failed = test("copies", rounds, 0);
    failed += test("copies and uploads", rounds, 1);
    failed += test("copies with pauses", rounds / 4, 2);
    failed += test("copies, uploads and pauses", rounds / 4, 3);
    printf("%s\n", failed ? "FAILED" : "OK");
    fflush(NULL);
    return failed != 0;
}
