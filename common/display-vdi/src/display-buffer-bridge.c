// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 UniOHOS Contributors

/*
 * L420X Display Buffer Bridge -- a single bounded component.
 *
 * Unifies allocator, PrivHandle, FD, Fence and HDI routing for OH display
 * buffers on the stock UOS 5.10.97 kernel (no dma_heap, no HDF, no HVGR).
 *
 * Strategy: wrap the stock vendor display-buffer VDI instead of reimplementing
 * its C++ interface.  At CreateDisplayBufferVdi() we dlopen a private copy of
 * the stock VDI, call its CreateDisplayBufferVdi(), copy the runtime vtable
 * (no hardcoded slot order), locate the method slots by dlsym of the exported
 * mangled symbols, and replace only:
 *   AllocMem  -> DRM CREATE_DUMB + PRIME fd + 320B PrivHandle
 *   Mmap      -> mmap(fd) and write back BufferHandle.virAddr
 *   Unmap     -> munmap
 *   FreeMem   -> close(fd)
 *   RegisterBuffer -> no-op success
 * All other methods are forwarded to the stock VDI unchanged.
 *
 * Boundaries: no kernel change, no HVGR, no baseline change.  Loaded only via
 * private mount namespace bind over the vendor VDI path.
 */
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

/* ---- minimal DRM UAPI (no external headers) ---- */
#define DRM_IOC_TYPE 'd'
#define IOC_NRBITS 8
#define IOC_TYPEBITS 8
#define IOC_SIZEBITS 14
#define IOC_NRSHIFT 0
#define IOC_TYPESHIFT (IOC_NRSHIFT + IOC_NRBITS)
#define IOC_SIZESHIFT (IOC_TYPESHIFT + IOC_TYPEBITS)
#define IOC_DIRSHIFT (IOC_SIZESHIFT + IOC_SIZEBITS)
#define IOC_NONE 0U
#define IOC_WRITE 1U
#define IOC_READ 2U
#define DRM_IOC(dir, type, nr, size) \
    (((dir) << IOC_DIRSHIFT) | ((type) << IOC_TYPESHIFT) | \
     ((nr) << IOC_NRSHIFT) | ((size) << IOC_SIZESHIFT))
#define DRM_IOWR(nr, s) DRM_IOC(IOC_READ | IOC_WRITE, DRM_IOC_TYPE, nr, sizeof(s))
#define DRM_IOW(nr, s) DRM_IOC(IOC_WRITE, DRM_IOC_TYPE, nr, sizeof(s))
#define DRM_IO(nr) DRM_IOC(IOC_NONE, DRM_IOC_TYPE, nr, 0)

struct drm_mode_create_dumb {
    uint32_t height, width, bpp, flags;
    uint32_t handle, pitch;
    uint64_t size;
};
struct drm_mode_destroy_dumb { uint32_t handle; };
struct drm_mode_map_dumb { uint32_t handle, pad; uint64_t offset; };
struct drm_prime_handle { uint32_t handle, flags; int32_t fd; };
struct drm_gem_close { uint32_t handle, pad; };

#define DRM_IOCTL_MODE_CREATE_DUMB DRM_IOWR(0xB2, struct drm_mode_create_dumb)
#define DRM_IOCTL_MODE_MAP_DUMB    DRM_IOWR(0xB3, struct drm_mode_map_dumb)
#define DRM_IOCTL_MODE_DESTROY_DUMB DRM_IOWR(0xB4, struct drm_mode_destroy_dumb)
#define DRM_IOCTL_PRIME_HANDLE_TO_FD DRM_IOWR(0x2D, struct drm_prime_handle)
#define DRM_IOCTL_GEM_CLOSE DRM_IOW(0x09, struct drm_gem_close)
#define DRM_IOCTL_SET_MASTER DRM_IO(0x1E)
#define DRM_CLOEXEC 0x80000U   /* O_CLOEXEC (02000000 octal) */
#define DRM_RDWR   0x2U        /* O_RDWR */

/* BufferHandle 56B prefix (OH HDI ABI). */
typedef struct {
    int32_t fd;
    int32_t width;
    int32_t stride;
    int32_t height;
    int32_t size;
    int32_t format;
    uint64_t usage;
    void *virAddr;
    uint64_t phyAddr;
    uint32_t reserveFds;
    uint32_t reserveInts;
    int32_t reserve[];
} BridgeBufferHandle;

#define BRIDGE_PRIV_INTS 66          /* 56 + 4*66 = 320B PrivHandle */
#define BRIDGE_PRIV_MAGIC 0x03141592U
#define BRIDGE_MAGIC_SLOT 19         /* reserve[19] @ +132 */

static void *g_stock_lib;
static void *g_stock_obj;
static void **g_stock_vtable;
static void **g_bridge_vtable;
static void *g_bridge_obj;
static int g_drm_fd = -1;
static int g_ready;

#define VTABLE_SLOTS 32

static void bridge_log(const char *msg, int a, int b)
{
    fprintf(stderr, "L420X_BRIDGE %s a=%d b=%d errno=%d\n", msg, a, b, errno);
}

static int bridge_drm_fd(void)
{
    if (g_drm_fd < 0) {
        g_drm_fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
        if (g_drm_fd >= 0) {
            /* M5-proven sequence requires DRM master for PRIME export here. */
            (void)ioctl(g_drm_fd, DRM_IOCTL_SET_MASTER, NULL);
        }
    }
    return g_drm_fd;
}

/* AllocInfo: width@0, height@4, usage@8 (u64), format@16. */
typedef struct {
    int32_t width, height;
    uint64_t usage;
    int32_t format;
} BridgeAllocInfo;

static int32_t bridge_AllocMem(void *self, const BridgeAllocInfo *info,
                              BridgeBufferHandle **out)
{
    int fd = bridge_drm_fd();
    if (fd < 0) { bridge_log("ALLOC_OPEN", 0, 0); return -1; }
    if (!info || !out || info->width <= 0 || info->height <= 0) {
        bridge_log("ALLOC_PARAM", info ? info->width : -1, info ? info->height : -1);
        return -3;
    }
    struct drm_mode_create_dumb dumb;
    memset(&dumb, 0, sizeof(dumb));
    dumb.width = (uint32_t)info->width;
    dumb.height = (uint32_t)info->height;
    dumb.bpp = 32;
    if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &dumb) < 0) {
        bridge_log("ALLOC_DUMB", (int)info->width, (int)info->height);
        return -1;
    }
    /* M5-proven order: MAP_DUMB before PRIME on this vendor driver. */
    struct drm_mode_map_dumb map;
    memset(&map, 0, sizeof(map));
    map.handle = dumb.handle;
    if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &map) < 0) {
        bridge_log("ALLOC_MAP_DUMB", (int)dumb.handle, 0);
    }
    struct drm_prime_handle prime;
    memset(&prime, 0, sizeof(prime));
    prime.handle = (uint32_t)dumb.handle;
    prime.flags = DRM_CLOEXEC | DRM_RDWR;
    prime.fd = -1;
    if (ioctl(fd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &prime) < 0) {
        bridge_log("ALLOC_PRIME", (int)dumb.handle, 0);
        struct drm_mode_destroy_dumb del = { .handle = (uint32_t)dumb.handle };
        (void)ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &del);
        return -1;
    }
    struct drm_gem_close close_req = { .handle = (uint32_t)dumb.handle, .pad = 0 };
    (void)ioctl(fd, DRM_IOCTL_GEM_CLOSE, &close_req);

    size_t bytes = sizeof(BridgeBufferHandle) + 4U * BRIDGE_PRIV_INTS;
    BridgeBufferHandle *h = (BridgeBufferHandle *)calloc(1, bytes);
    if (!h) { close(prime.fd); bridge_log("ALLOC_MALLOC", 0, 0); return -1; }
    h->fd = prime.fd;
    h->width = (int32_t)info->width;
    h->height = (int32_t)info->height;
    h->stride = (int32_t)dumb.pitch;
    h->size = (int32_t)dumb.size;
    h->format = info->format;
    h->usage = info->usage;
    h->virAddr = NULL;
    h->phyAddr = 0;
    h->reserveFds = 0;
    h->reserveInts = BRIDGE_PRIV_INTS;
    for (int i = 0; i < BRIDGE_PRIV_INTS; i++) h->reserve[i] = -1;
    h->reserve[BRIDGE_MAGIC_SLOT] = (int32_t)BRIDGE_PRIV_MAGIC;
    *out = h;
    fprintf(stderr, "L420X_BRIDGE ALLOC fd=%d %dx%d stride=%d size=%d fmt=%d usage=%llx\n",
            h->fd, h->width, h->height, h->stride, h->size, h->format,
            (unsigned long long)h->usage);
    return 0;
}

static int32_t bridge_Mmap(void *self, const BridgeBufferHandle *h)
{
    if (!h || h->fd < 0) return -3;
    void *p = mmap(NULL, (size_t)h->size, PROT_READ | PROT_WRITE,
                   MAP_SHARED, h->fd, 0);
    if (p == MAP_FAILED) { bridge_log("MMAP_FAIL", h->fd, h->size); return -1; }
    /* write back virAddr; consumers rely on it (HarmonyMac finding). */
    ((BridgeBufferHandle *)h)->virAddr = p;
    memset(p, 0, (size_t)h->size);
    fprintf(stderr, "L420X_BRIDGE MMAP fd=%d size=%d vir=%p\n",
            h->fd, h->size, p);
    return 0;
}

static int32_t bridge_Unmap(void *self, const BridgeBufferHandle *h)
{
    if (!h || !h->virAddr || h->size <= 0) return -3;
    munmap(h->virAddr, (size_t)h->size);
    ((BridgeBufferHandle *)h)->virAddr = NULL;
    return 0;
}

static int32_t bridge_FreeMem(void *self, const BridgeBufferHandle *h)
{
    if (!h) return -3;
    if (h->virAddr && h->size > 0) munmap(h->virAddr, (size_t)h->size);
    if (h->fd >= 0) close(h->fd);
    free((void *)h);
    return 0;
}

static int32_t bridge_RegisterBuffer(void *self, const BridgeBufferHandle *h)
{
    return h ? 0 : -3;
}

static int32_t bridge_CloneDma(void *self, const BridgeBufferHandle *src,
                               BridgeBufferHandle **dst)
{
    (void)self; (void)src; (void)dst;
    return -5; /* DISPLAY_NOT_SUPPORT */
}

/* ---- vtable wrapper ---- */
static void replace_slot(void *sym, void *replacement)
{
    if (!sym) return;
    for (int i = 0; i < VTABLE_SLOTS; i++) {
        if (g_bridge_vtable[i] == sym) {
            g_bridge_vtable[i] = replacement;
            return;
        }
    }
}

static int bridge_init(void)
{
    if (g_ready) return 0;
    g_stock_lib = dlopen("/data/libstock_display_buffer_vdi.z.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_stock_lib) {
        bridge_log("DLOPEN_STOCK", 0, 0);
        fprintf(stderr, "L420X_BRIDGE dlerror=%s\n", dlerror());
        return -1;
    }
    void *(*stock_create)(void) =
        (void *(*)(void))dlsym(g_stock_lib, "CreateDisplayBufferVdi");
    if (!stock_create) { bridge_log("DLSYM_CREATE", 0, 0); return -1; }
    g_stock_obj = stock_create();
    if (!g_stock_obj) { bridge_log("STOCK_CREATE", 0, 0); return -1; }
    g_stock_vtable = *(void ***)g_stock_obj;
    if (!g_stock_vtable) { bridge_log("STOCK_VTABLE", 0, 0); return -1; }
    g_bridge_vtable = (void **)malloc(sizeof(void *) * VTABLE_SLOTS);
    if (!g_bridge_vtable) { bridge_log("VTABLE_MALLOC", 0, 0); return -1; }
    /* 32 slots covers the observed gralloc DisplayBufferVdiImpl vtable.
     * Revisit this bound if the vendor ABI grows. */
    memcpy(g_bridge_vtable, g_stock_vtable, sizeof(void *) * VTABLE_SLOTS);

    replace_slot(dlsym(g_stock_lib,
        "_ZNK7gralloc20DisplayBufferVdiImpl8AllocMemERKN4OHOS3HDI7Display6Buffer4V1_09AllocInfoERP12BufferHandle"),
        (void *)bridge_AllocMem);
    replace_slot(dlsym(g_stock_lib,
        "_ZNK7gralloc20DisplayBufferVdiImpl4MmapERK12BufferHandle"),
        (void *)bridge_Mmap);
    replace_slot(dlsym(g_stock_lib,
        "_ZNK7gralloc20DisplayBufferVdiImpl5UnmapERK12BufferHandle"),
        (void *)bridge_Unmap);
    replace_slot(dlsym(g_stock_lib,
        "_ZNK7gralloc20DisplayBufferVdiImpl7FreeMemERK12BufferHandle"),
        (void *)bridge_FreeMem);
    replace_slot(dlsym(g_stock_lib,
        "_ZN7gralloc20DisplayBufferVdiImpl14RegisterBufferERK12BufferHandle"),
        (void *)bridge_RegisterBuffer);
    replace_slot(dlsym(g_stock_lib,
        "_ZNK7gralloc20DisplayBufferVdiImpl20CloneDmaBufferHandleERK12BufferHandleRPS1_"),
        (void *)bridge_CloneDma);

    g_bridge_obj = malloc(sizeof(void *));
    if (!g_bridge_obj) { bridge_log("OBJ_MALLOC", 0, 0); return -1; }
    *(void **)g_bridge_obj = g_bridge_vtable;
    g_ready = 1;
    fprintf(stderr, "L420X_BRIDGE READY stock=%p vtable=%p obj=%p\n",
            g_stock_obj, (void *)g_stock_vtable, g_bridge_obj);
    return 0;
}

/* ---- exported VDI entry points ---- */
void *CreateDisplayBufferVdi(void)
{
    if (bridge_init() != 0) return NULL;
    return g_bridge_obj;
}

void DestroyDisplayBufferVdi(void *obj)
{
    (void)obj;
    /* Keep the wrapper and stock objects alive for the process lifetime;
     * the stock HDI service destroys its proxy, not our shared wrapper. */
}
