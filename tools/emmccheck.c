/* Checks the built-in storage: partition table, checksums of some partitions, reading speed, and that a write to a place that is not for
 * LiberNT is refused (it writes back what was just read, so nothing changes even if the write goes through).
 * usage: emmccheck [partition-to-write-test]   with a name, that partition gets a real write test of 64 MB from its start + 16 MB */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PIECE 0x100000
static HANDLE Disk; static unsigned Table[256]; static unsigned char *Buffer;
static unsigned Crc(unsigned c, const unsigned char *b, size_t n) { c = ~c; while (n--) c = Table[(c ^ *b++) & 255] ^ (c >> 8); return ~c; }
static BOOL At(unsigned long long Offset, DWORD Size, BOOL Write)
{
    LARGE_INTEGER p; DWORD r = 0; p.QuadPart = Offset;
    if (!SetFilePointerEx(Disk, p, NULL, FILE_BEGIN)) return FALSE;
    return (Write ? WriteFile(Disk, Buffer, Size, &r, NULL) : ReadFile(Disk, Buffer, Size, &r, NULL)) && r == Size;
}
int main(int c, char **v)
{
    static const char *Sums[] = { "abl_a", "boot_a", "devcfg_a", "vbmeta_a", "xbl_a", "ImageFv", NULL }; char Path[40], Name[37]; unsigned char *Entries, *e; int i, k, d, n = 0; DWORD r;
    for (i = 0; i < 256; ++i) { unsigned x = i; for (k = 0; k < 8; ++k) x = x & 1 ? x >> 1 ^ 0xedb88320 : x >> 1; Table[i] = x; }
    Buffer = VirtualAlloc(NULL, PIECE, MEM_COMMIT, PAGE_READWRITE); Entries = malloc(128 * 128);
    for (d = 0; d < 4; ++d)
    {
        GET_LENGTH_INFORMATION l = { 0 };
        sprintf(Path, "\\\\.\\PhysicalDrive%d", d); Disk = CreateFileA(Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
        if (Disk == INVALID_HANDLE_VALUE) { printf("%s: error %lu\n", Path, GetLastError()); continue; }
        DeviceIoControl(Disk, IOCTL_DISK_GET_LENGTH_INFO, NULL, 0, &l, sizeof(l), &r, NULL);
        printf("%s: %I64u bytes\n", Path, l.Length.QuadPart);
        if (!At(0, 0x5000, FALSE)) { printf("  cannot read: error %lu\n", GetLastError()); CloseHandle(Disk); continue; }
        if (!memcmp(Buffer + 512, "EFI PART", 8)) { n = *(int *)(Buffer + 512 + 80); if (n > 128) n = 128; break; }
        CloseHandle(Disk);
    }
    if (d == 4) { printf("no disk with a GUID partition table\n"); return 1; }
    memcpy(Entries, Buffer + 1024, 128 * n); printf("table: %d entries, crc %08x\n", n, Crc(0, Entries, 128 * n));
    for (i = 0; i < n; ++i)
    {
        unsigned long long First, Last, o, End; DWORD t; unsigned s = 0;
        e = Entries + 128 * i; First = *(unsigned long long *)(e + 32); Last = *(unsigned long long *)(e + 40); End = (Last + 1) * 512;
        for (k = 0; k < 36; ++k) Name[k] = e[56 + 2 * k]; Name[36] = 0;
        for (k = 0; Sums[k] && strcmp(Sums[k], Name); ++k) ;
        if (Sums[k])
        {
            t = GetTickCount();
            for (o = First * 512; o < End; o += PIECE) { DWORD z = (DWORD)min(End - o, PIECE); if (!At(o, z, FALSE)) { printf("%s: read error %lu at %I64u\n", Name, GetLastError(), o); break; } s = Crc(s, Buffer, z); }
            t = GetTickCount() - t; printf("%s: %I64u KB crc %08x, %lu ms\n", Name, (End - First * 512) / 1024, s, t);
        }
        if (!strcmp(Name, "misc")) /* zeros on this phone apart from its start */
        {
            if (!At((Last - 7) * 512, 4096, FALSE)) printf("misc: read error %lu\n", GetLastError());
            else { SetLastError(0); printf("misc: write %s, error %lu (it has to be refused)\n", At((Last - 7) * 512, 4096, TRUE) ? "WENT THROUGH" : "refused", GetLastError()); }
        }
        if (!strcmp(Name, "userdata"))
        {
            t = GetTickCount(); for (o = 0; o < 256; ++o) if (!At(First * 512 + o * PIECE, PIECE, FALSE)) { printf("userdata: read error %lu\n", GetLastError()); break; }
            t = GetTickCount() - t; printf("reading: %I64u MB in %lu ms, %I64u MB/s\n", o, t, t ? o * 1000 / t : 0);
            t = GetTickCount(); for (o = 0; o < 2000; ++o) if (!At(First * 512 + (o * 7919 % 4096) * PIECE, 4096, FALSE)) break;
            t = GetTickCount() - t; printf("small reads: %I64u of 4 KB in %lu ms\n", o, t);
        }
        if (c > 1 && !strcmp(Name, v[1]))
        {
            unsigned x, Bad = 0; unsigned long long b = First * 512 + 16 * PIECE; DWORD w; unsigned j;
            t = GetTickCount(); for (o = 0; o < 64; ++o) { for (x = 0; x < PIECE / 4; ++x) ((unsigned *)Buffer)[x] = (unsigned)(o << 20) ^ x * 2654435761u; if (!At(b + o * PIECE, PIECE, TRUE)) { printf("%s: write error %lu\n", Name, GetLastError()); return 1; } }
            FlushFileBuffers(Disk); w = GetTickCount() - t; t = GetTickCount();
            for (o = 0; o < 64; ++o) { if (!At(b + o * PIECE, PIECE, FALSE)) { printf("%s: read error %lu\n", Name, GetLastError()); return 1; } for (j = 0; j < PIECE / 4; ++j) Bad += ((unsigned *)Buffer)[j] != ((unsigned)(o << 20) ^ j * 2654435761u); }
            printf("%s: 64 MB written in %lu ms, read in %lu ms, %u wrong words\n", Name, w, GetTickCount() - t, Bad);
        }
    }
    fflush(NULL); return 0;
}
