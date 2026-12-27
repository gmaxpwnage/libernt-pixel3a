/* Runs U-Boot's slot_ok on this phone's real partition tables, in memory, with a power loss after every write.
   build: sed "/^#include/d" u-boot/src/cmd/qcom_slot.c > qcom_slot.inc; gcc -w -I . -o slot-ok-test tools/slot-ok-test.c -lz    usage: slot-ok-test gpt-primary.bin gpt-backup.bin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <zlib.h>
typedef uint64_t u64; typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef unsigned long lbaint_t;
#define __packed __attribute__((packed))
typedef struct { u8 b[16]; } efi_guid_t;
typedef struct { u64 signature; u32 revision, header_size, header_crc32, reserved1; u64 my_lba, alternate_lba, first_usable_lba, last_usable_lba; efi_guid_t disk_guid; u64 partition_entry_lba; u32 num_partition_entries, sizeof_partition_entry, partition_entry_array_crc32; } __packed gpt_header;
#define PARTNAME_SZ 36
typedef struct { efi_guid_t partition_type_guid, unique_partition_guid; u64 starting_lba, ending_lba; union { u64 raw; } attributes; u16 partition_name[PARTNAME_SZ]; } __packed gpt_entry;
#define GPT_HEADER_SIGNATURE_UBOOT 0x5452415020494645ULL
#define GPT_PRIMARY_PARTITION_TABLE_LBA 1ULL
#define BIT_ULL(n) (1ULL << (n))
#define DIV_ROUND_UP(a, b) (((a) + (b) - 1) / (b))
#define le16_to_cpu(x) (x)
#define le32_to_cpu(x) (x)
#define le64_to_cpu(x) (x)
#define cpu_to_le32(x) (x)
#define cpu_to_le64(x) (x)
#define malloc_cache_aligned malloc
struct blk_desc { lbaint_t lba; unsigned long blksz; };
struct cmd_tbl;
enum { CMD_RET_SUCCESS, CMD_RET_FAILURE, CMD_RET_USAGE = -1 };
#define U_BOOT_CMD(...)
#define HEAD 64
#define TOTAL 122142720ul
static u8 Disk[2 * HEAD][512], Start[2 * HEAD][512]; static int Writes, Allowed;
static u8 *at(lbaint_t l) { if (l < HEAD) return Disk[l]; if (l >= TOTAL - HEAD && l < TOTAL) return Disk[l - (TOTAL - 2 * HEAD)]; printf("access outside of the tables: %lu\n", l); abort(); }
static lbaint_t blk_dread(struct blk_desc *d, lbaint_t l, lbaint_t n, void *p) { for (lbaint_t i = 0; i < n; i++) memcpy((u8 *)p + i * 512, at(l + i), 512); return n; }
static lbaint_t blk_dwrite(struct blk_desc *d, lbaint_t l, lbaint_t n, const void *p) { if (Writes == Allowed) return 0; Writes++; for (lbaint_t i = 0; i < n; i++) memcpy(at(l + i), (const u8 *)p + i * 512, 512); return n; }
static int blk_get_device_by_str(const char *i, const char *n, struct blk_desc **d) { return -1; }
#define printf(...) (Quiet ? 0 : printf(__VA_ARGS__))
static int Quiet;
#include "qcom_slot.inc"
#undef printf
static bool Shared, Saved; static struct blk_desc D = { TOTAL, 512 }; static int Bad;
#define CHECK(x) do { if (!(x)) { Bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static bool good(lbaint_t l, u64 *a) { struct gpt_copy c = {}; int r = read_copy(&D, l, "boot_b", &c); if (!r) *a = c.boot->attributes.raw; free(c.head); free(c.entries); return !r; }
static void set(u64 a) { if (Saved) memcpy(Disk, Start, sizeof(Disk)); Saved = true; struct gpt_copy m = {}, b = {}; if (read_copy(&D, 1, "boot_b", &m) || read_copy(&D, TOTAL - 1, "boot_b", &b)) { puts("the tables are not valid"); exit(1); } if (b.entry_lba == m.entry_lba) Shared = true; m.boot->attributes.raw = b.boot->attributes.raw = a & ~SLOT_SUCCESSFUL; if (a & SLOT_SUCCESSFUL) abort(); Allowed = 99; write_mark(&D, &m, &b); m.boot->attributes.raw = b.boot->attributes.raw = a;
    m.head->partition_entry_array_crc32 = b.head->partition_entry_array_crc32 = crc32(0, (u8 *)m.entries, m.count * 128); m.head->header_crc32 = header_crc(m.head); b.head->header_crc32 = header_crc(b.head); memcpy(at(1), m.head, 512); memcpy(at(TOTAL - 1), b.head, 512); memcpy(at(m.entry_lba), m.entries, m.count * 128); if (!Shared) memcpy(at(b.entry_lba), b.entries, b.count * 128);
    free(m.head); free(m.entries); free(b.head); free(b.entries); memcpy(Start, Disk, sizeof(Disk)); Writes = 0; }
/* The usual layout: the backup has entries of its own */
static void separate(void) { memcpy(Disk, Start, sizeof(Disk)); gpt_header *h = (gpt_header *)at(TOTAL - 1); memcpy(at(TOTAL - 33), at(2), 32 * 512); h->partition_entry_lba = TOTAL - 33; h->header_crc32 = header_crc(h); Shared = false; Saved = false; }
static void run(void)
{
    u64 a, b; int i, w = Shared ? 3 : 4, diff = 0;

    Quiet = 0; set(0x1full << 48); CHECK(!slot_successful(&D, 'b')); CHECK(Writes == w && good(1, &a) && good(TOTAL - 1, &b) && a == (0x5full << 48) && a == b);
    for (i = 0; i < sizeof(Disk); i++) diff += ((u8 *)Disk)[i] != ((u8 *)Start)[i]; printf("%s entries: %d writes, %d bytes changed\n", Shared ? "shared" : "separate", Writes, diff); CHECK(diff <= 2 * (1 + 4 + 4));
    Writes = 0; CHECK(!slot_successful(&D, 'b') && !Writes);             /* a second start writes nothing */
    Quiet = 1;
    set(0x1bull << 48); CHECK(!slot_successful(&D, 'b') && !Writes);     /* not active */
    set(0x9full << 48); CHECK(!slot_successful(&D, 'b') && !Writes);     /* unbootable */
    for (i = 0; i < w; i++) { set(0x1full << 48); Allowed = i; CHECK(slot_successful(&D, 'b')); CHECK(good(1, &a) + good(TOTAL - 1, &b) >= 1); }  /* power loss */
    for (i = 0; i < 2; i++) { set(0x1full << 48); at(i ? TOTAL - 1 : 1)[60] ^= 1; CHECK(slot_successful(&D, 'b') && !Writes); at(i ? TOTAL - 1 : 1)[60] ^= 1; }  /* a broken table is left alone */
    set(0x1full << 48); at(2)[3] ^= 1; CHECK(slot_successful(&D, 'b') && !Writes); at(2)[3] ^= 1;
}
int main(int n, char **v)
{
    FILE *f = fopen(v[1], "rb"); fread(Disk, 1, HEAD * 512, f); fclose(f);
    f = fopen(v[2], "rb"); fseek(f, 0, SEEK_END); long s = ftell(f); rewind(f); fread((u8 *)Disk + sizeof(Disk) - s, 1, s, f); fclose(f);
    set(0x1full << 48); CHECK(Shared); run(); separate(); run();
    puts(Bad ? "FAILED" : "all good"); return !!Bad;
}
