/*
 * Preload next to Mesa's fake Adreno (libfreedreno_noop_drm_shim.so) to make it behave like the Pixel 3a's driver:
 * same answers, same address range, and submitted work completes (time stamps are written, so buffers get recycled).
 *   PHONE_COHERENT=1   offer cache-shared memory
 *   FAKEGPU_REGS=file  on exit, append the registers that the command streams wrote (W) and read (R)
 *   FAKEGPU_LOG=1      print each submission
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <xf86drm.h>
#include "drm-uapi/msm_drm.h"

#define VA_START 0x80000000ull
#define VA_END   0x100000000ull
#define MAX_BO   8192

static struct bo { uint64_t iova, size; uint32_t *map; char used; } bos[MAX_BO];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t touched[0x40000];
static uint32_t fence, unknown[128];
static int drm;
static int (*wr)(int, unsigned long, void *, unsigned long);
static int (*io)(int, unsigned long, void *);

__attribute__((constructor)) static void start(void)
{
   wr = dlsym(RTLD_NEXT, "drmCommandWriteRead");
   io = dlsym(RTLD_NEXT, "drmIoctl");
}

__attribute__((destructor)) static void finish(void)
{
   const char *name = getenv("FAKEGPU_REGS");
   FILE *f = name ? fopen(name, "a") : NULL;
   if (!f) return;
   for (unsigned r = 0; r < 0x40000; r++) {
      if (touched[r] & 1) fprintf(f, "W %05x\n", r);
      if (touched[r] & 2) fprintf(f, "R %05x\n", r);
   }
   for (unsigned o = 0; o < 128; o++)
      if (unknown[o]) fprintf(f, "P %02x %u\n", o, unknown[o]);
   fclose(f);
}

static uint32_t *at(uint64_t iova, uint64_t bytes)
{
   for (unsigned i = 0; i < MAX_BO; i++) {
      struct bo *b = &bos[i];
      if (!b->used || iova < b->iova || iova + bytes > b->iova + b->size) continue;
      if (!b->map) {
         struct drm_msm_gem_info q = { .handle = i, .info = MSM_INFO_GET_OFFSET };
         if (wr(drm, DRM_MSM_GEM_INFO, &q, sizeof(q))) return NULL;
         b->map = mmap(NULL, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, drm, q.value);
         if (b->map == MAP_FAILED) { b->map = NULL; return NULL; }
      }
      return b->map + (iova - b->iova) / 4;
   }
   fprintf(stderr, "fakegpu: no buffer at %llx\n", (unsigned long long)iova);
   return NULL;
}

static void regs(uint32_t first, uint32_t count, int how)
{
   for (uint32_t r = first; r < first + count && r < 0x40000; r++) touched[r] |= how;
}

static void run(uint64_t iova, uint32_t dwords, int depth)
{
   uint32_t *c = dwords ? at(iova, dwords * 4ull) : NULL, *m;
   if (!c || depth > 4) return;
   for (uint32_t i = 0; i < dwords;) {
      uint32_t h = c[i++], n, *a = c + i;
      if (h >> 28 == 4) {
         n = h & 0x7f;
         regs(h >> 8 & 0x3ffff, n, 1);
      } else if (h >> 28 == 7) {
         uint32_t op = h >> 16 & 0x7f;
         n = h & 0x3fff;
         if (i + n > dwords) { fprintf(stderr, "fakegpu: packet %02x too long\n", op); return; }
         uint64_t where = n >= 3 ? a[1] | (uint64_t)a[2] << 32 : 0;
         unknown[op]++;
         switch (op) {
         case 0x3f: run(a[0] | (uint64_t)a[1] << 32, a[2] & 0xfffff, depth + 1); break;       /* CP_INDIRECT_BUFFER */
         case 0x43: for (uint32_t g = 0; g + 2 < n; g += 3)                                   /* CP_SET_DRAW_STATE */
                       if (a[g] & 0xffff) run(a[g + 1] | (uint64_t)a[g + 2] << 32, a[g] & 0xffff, depth + 1);
                    break;
         case 0x46: if (n >= 4 && a[0] & 1u << 30 && (m = at(where, 4))) *m = a[3]; break;    /* CP_EVENT_WRITE */
         case 0x3d: if (n >= 3 && (m = at(a[0] | (uint64_t)a[1] << 32, (n - 2) * 4)))         /* CP_MEM_WRITE */
                       memcpy(m, a + 2, (n - 2) * 4);
                    break;
         case 0x3e: regs(a[0] & 0x3ffff, a[0] >> 18 & 0xfff ? a[0] >> 18 & 0xfff : 1, 2); break; /* CP_REG_TO_MEM */
         case 0x42: regs(a[0] & 0x3ffff, a[0] >> 19 & 0x7ff ? a[0] >> 19 & 0x7ff : 1, 1); break; /* CP_MEM_TO_REG */
         case 0x5c: for (uint32_t g = 0; g + 1 < n; g += 2) regs(a[g] & 0x3ffff, 1, 1); break; /* CP_CONTEXT_REG_BUNCH */
         case 0x6d: if (n > 2) regs(a[1] & 0x3ffff, n - 2, 1); break;                         /* CP_REG_WRITE */
         case 0x39: if (!(a[0] & 1u << 18)) regs(a[0] & 0x3ffff, 1, 2); break;                /* CP_REG_TEST */
         case 0x55: if (n > 2 && a[2] & 0xfffff) run(a[0] | (uint64_t)a[1] << 32, a[2] & 0xfffff, depth + 1); break; /* CP_SET_AMBLE */
         case 0x21: regs(a[0] & 0x3ffff, 1, 3); if (a[0] >> 31) regs(a[1] & 0x3ffff, 1, 2); if (a[0] >> 30 & 1) regs(a[2] & 0x3ffff, 1, 2); break;                                        /* CP_REG_RMW */
         case 0x3c: if (!(a[0] & 0x10)) regs(a[1] & 0x3ffff, 1, 2); break;                    /* CP_WAIT_REG_MEM */
         }
      } else {
         fprintf(stderr, "fakegpu: bad header %08x at %u of %u\n", h, i - 1, dwords);
         return;
      }
      i += n;
   }
}

static uint64_t place(uint64_t size)
{
   uint64_t p = VA_START;
   for (int again = 1; again;) {
      again = 0;
      for (unsigned i = 0; i < MAX_BO; i++)
         if (bos[i].used && p < bos[i].iova + bos[i].size && bos[i].iova < p + size) {
            p = bos[i].iova + bos[i].size; again = 1;
         }
   }
   return p + size <= VA_END ? p : 0;
}

static int param(struct drm_msm_param *q)
{
   switch (q->param) {
   case MSM_PARAM_GPU_ID: q->value = 615; return 0;
   case MSM_PARAM_CHIP_ID: q->value = 0x06010501; return 0;
   case MSM_PARAM_GMEM_SIZE: q->value = 0x80000; return 0;
   case MSM_PARAM_GMEM_BASE: q->value = 0x100000; return 0;
   case MSM_PARAM_MAX_FREQ: q->value = 430000000; return 0;
   case MSM_PARAM_PRIORITIES: q->value = 1; return 0;
   case MSM_PARAM_VA_START: q->value = VA_START; return 0;
   case MSM_PARAM_VA_SIZE: q->value = VA_END - VA_START; return 0;
   case MSM_PARAM_TIMESTAMP: case MSM_PARAM_FAULTS: q->value = 0; return 0;
   default: return -EINVAL;
   }
}

int drmCommandWriteRead(int fd, unsigned long cmd, void *data, unsigned long size)
{
   int ret = 0;
   if (!wr) start();
   pthread_mutex_lock(&lock);
   drm = fd;
   if (cmd == DRM_MSM_GET_PARAM) {
      ret = param(data);
   } else if (cmd == DRM_MSM_GEM_NEW) {
      struct drm_msm_gem_new *q = data;
      if ((q->flags & MSM_BO_CACHED_COHERENT) == MSM_BO_CACHED_COHERENT && !getenv("PHONE_COHERENT")) ret = -EINVAL;
      else if (!(ret = wr(fd, cmd, data, size))) {
         uint64_t bytes = (q->size + 4095) & ~4095ull, p = place(bytes);
         if (!p || q->handle >= MAX_BO) { fprintf(stderr, "fakegpu: out of addresses\n"); abort(); }
         bos[q->handle] = (struct bo){ .iova = p, .size = bytes, .used = 1 };
      }
   } else if (cmd == DRM_MSM_GEM_INFO && ((struct drm_msm_gem_info *)data)->info == MSM_INFO_GET_IOVA) {
      struct drm_msm_gem_info *q = data;
      if (q->handle < MAX_BO && bos[q->handle].used) q->value = bos[q->handle].iova; else ret = -ENOENT;
   } else if (cmd == DRM_MSM_GEM_SUBMIT) {
      struct drm_msm_gem_submit *q = data;
      struct drm_msm_gem_submit_bo *b = (void *)(uintptr_t)q->bos;
      struct drm_msm_gem_submit_cmd *c = (void *)(uintptr_t)q->cmds;
      if (getenv("FAKEGPU_LOG")) fprintf(stderr, "fakegpu: submit %u: %u commands, %u buffers\n", fence + 1, q->nr_cmds, q->nr_bos);
      for (uint32_t i = 0; i < q->nr_cmds; i++)
         run(bos[b[c[i].submit_idx].handle].iova + c[i].submit_offset, c[i].size / 4, 0);
      q->fence = ++fence; q->fence_fd = -1;
   } else {
      ret = wr(fd, cmd, data, size);
   }
   pthread_mutex_unlock(&lock);
   if (ret < 0) errno = -ret;
   return ret;
}

int drmIoctl(int fd, unsigned long code, void *arg)
{
   if (!io) start();
   if (code == DRM_IOCTL_GEM_CLOSE) {
      uint32_t h = ((struct drm_gem_close *)arg)->handle;
      pthread_mutex_lock(&lock);
      if (h < MAX_BO && bos[h].used) {
         if (bos[h].map) munmap(bos[h].map, bos[h].size);
         memset(&bos[h], 0, sizeof(bos[h]));
      }
      pthread_mutex_unlock(&lock);
   }
   return io(fd, code, arg);
}
