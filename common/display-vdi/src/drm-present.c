// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 UniOHOS Contributors

#include "drm-present.h"

#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef DRM_MODE_CONNECTED
#define DRM_MODE_CONNECTED 1
#endif

#define DRM_PRESENT_MAX_BUFFERS 16U

struct drm_present {
    int fd;
    int master;
    int changed;
    uint32_t crtc;
    uint32_t original_fb;
    uint32_t original_x;
    uint32_t original_y;
    struct drm_mode_modeinfo original_mode;
    uint32_t *connectors;
    uint32_t connector_count;
    uint32_t current_fb;
    uint64_t sequence;
    struct drm_present_buffer buffers[DRM_PRESENT_MAX_BUFFERS];
    size_t buffer_count;
};

struct drm_event_local {
    uint32_t type;
    uint32_t length;
    uint64_t sequence;
};

static int xioctl(int fd, unsigned long request, void *arg)
{
    int rc;
    do {
        rc = ioctl(fd, request, arg);
    } while (rc < 0 && errno == EINTR);
    return rc;
}

static struct drm_mode_card_res get_resources(int fd)
{
    struct drm_mode_card_res res;
    memset(&res, 0, sizeof(res));
    if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0 &&
        errno != EFAULT && errno != ENOSPC) return res;
    if (res.count_fbs) res.fb_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_fbs, sizeof(uint32_t));
    if (res.count_crtcs) res.crtc_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_crtcs, sizeof(uint32_t));
    if (res.count_connectors) res.connector_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_connectors, sizeof(uint32_t));
    if (res.count_encoders) res.encoder_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_encoders, sizeof(uint32_t));
    if ((res.count_fbs && !res.fb_id_ptr) || (res.count_crtcs && !res.crtc_id_ptr) ||
        (res.count_connectors && !res.connector_id_ptr) || (res.count_encoders && !res.encoder_id_ptr)) {
        free((void *)(uintptr_t)res.fb_id_ptr);
        free((void *)(uintptr_t)res.crtc_id_ptr);
        free((void *)(uintptr_t)res.connector_id_ptr);
        free((void *)(uintptr_t)res.encoder_id_ptr);
        memset(&res, 0, sizeof(res));
        return res;
    }
    if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        free((void *)(uintptr_t)res.fb_id_ptr);
        free((void *)(uintptr_t)res.crtc_id_ptr);
        free((void *)(uintptr_t)res.connector_id_ptr);
        free((void *)(uintptr_t)res.encoder_id_ptr);
        memset(&res, 0, sizeof(res));
    }
    return res;
}

static void free_resources(struct drm_mode_card_res *res)
{
    free((void *)(uintptr_t)res->fb_id_ptr);
    free((void *)(uintptr_t)res->crtc_id_ptr);
    free((void *)(uintptr_t)res->connector_id_ptr);
    free((void *)(uintptr_t)res->encoder_id_ptr);
}

static struct drm_mode_get_connector get_connector(int fd, uint32_t id)
{
    struct drm_mode_get_connector conn;
    memset(&conn, 0, sizeof(conn));
    conn.connector_id = id;
    if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0 &&
        errno != EFAULT && errno != ENOSPC) return conn;
    if (conn.count_modes) conn.modes_ptr = (uint64_t)(uintptr_t)calloc(conn.count_modes, sizeof(struct drm_mode_modeinfo));
    if (conn.count_props) {
        conn.props_ptr = (uint64_t)(uintptr_t)calloc(conn.count_props, sizeof(uint32_t));
        conn.prop_values_ptr = (uint64_t)(uintptr_t)calloc(conn.count_props, sizeof(uint64_t));
    }
    if (conn.count_encoders) conn.encoders_ptr = (uint64_t)(uintptr_t)calloc(conn.count_encoders, sizeof(uint32_t));
    if ((conn.count_modes && !conn.modes_ptr) || (conn.count_props && (!conn.props_ptr || !conn.prop_values_ptr)) ||
        (conn.count_encoders && !conn.encoders_ptr)) {
        free((void *)(uintptr_t)conn.modes_ptr);
        free((void *)(uintptr_t)conn.props_ptr);
        free((void *)(uintptr_t)conn.prop_values_ptr);
        free((void *)(uintptr_t)conn.encoders_ptr);
        memset(&conn, 0, sizeof(conn));
        return conn;
    }
    if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) {
        free((void *)(uintptr_t)conn.modes_ptr);
        free((void *)(uintptr_t)conn.props_ptr);
        free((void *)(uintptr_t)conn.prop_values_ptr);
        free((void *)(uintptr_t)conn.encoders_ptr);
        memset(&conn, 0, sizeof(conn));
    }
    return conn;
}

static void free_connector(struct drm_mode_get_connector *conn)
{
    free((void *)(uintptr_t)conn->modes_ptr);
    free((void *)(uintptr_t)conn->props_ptr);
    free((void *)(uintptr_t)conn->prop_values_ptr);
    free((void *)(uintptr_t)conn->encoders_ptr);
}

static int find_active(struct drm_present *present)
{
    struct drm_mode_card_res res = get_resources(present->fd);
    if (!res.connector_id_ptr) return -1;
    present->connectors = calloc(res.count_connectors, sizeof(uint32_t));
    if (!present->connectors) {
        free_resources(&res);
        return -1;
    }
    uint32_t *ids = (uint32_t *)(uintptr_t)res.connector_id_ptr;
    int found = -1;
    for (uint32_t i = 0; i < res.count_connectors; i++) {
        struct drm_mode_get_connector conn = get_connector(present->fd, ids[i]);
        if (!conn.modes_ptr || conn.connection != DRM_MODE_CONNECTED || !conn.encoder_id) {
            free_connector(&conn);
            continue;
        }
        struct drm_mode_get_encoder enc;
        memset(&enc, 0, sizeof(enc));
        enc.encoder_id = conn.encoder_id;
        if (xioctl(present->fd, DRM_IOCTL_MODE_GETENCODER, &enc) < 0 || !enc.crtc_id) {
            free_connector(&conn);
            continue;
        }
        struct drm_mode_crtc crtc;
        memset(&crtc, 0, sizeof(crtc));
        crtc.crtc_id = enc.crtc_id;
        if (xioctl(present->fd, DRM_IOCTL_MODE_GETCRTC, &crtc) < 0 || !crtc.mode_valid) {
            free_connector(&conn);
            continue;
        }
        present->crtc = crtc.crtc_id;
        present->original_fb = crtc.fb_id;
        present->original_x = crtc.x;
        present->original_y = crtc.y;
        present->original_mode = crtc.mode;
        present->connectors[present->connector_count++] = ids[i];
        found = 0;
        free_connector(&conn);
        break;
    }
    free_resources(&res);
    return found;
}

static int set_crtc(struct drm_present *present, uint32_t fb)
{
    struct drm_mode_crtc crtc;
    memset(&crtc, 0, sizeof(crtc));
    crtc.set_connectors_ptr = (uint64_t)(uintptr_t)present->connectors;
    crtc.count_connectors = present->connector_count;
    crtc.crtc_id = present->crtc;
    crtc.fb_id = fb;
    crtc.x = present->original_x;
    crtc.y = present->original_y;
    crtc.mode_valid = 1;
    crtc.mode = present->original_mode;
    return xioctl(present->fd, DRM_IOCTL_MODE_SETCRTC, &crtc);
}

static int wait_flip(struct drm_present *present, uint64_t sequence)
{
    struct pollfd pfd = { .fd = present->fd, .events = POLLIN };
    int rc = poll(&pfd, 1, 3000);
    if (rc <= 0) return -1;
    unsigned char data[256];
    ssize_t got = read(present->fd, data, sizeof(data));
    if (got < (ssize_t)sizeof(struct drm_event_local)) return -1;
    struct drm_event_local *event = (struct drm_event_local *)data;
    while ((unsigned char *)event < data + got) {
        if (event->type == DRM_EVENT_FLIP_COMPLETE && event->sequence == sequence) return 0;
        event = (struct drm_event_local *)((unsigned char *)event + event->length);
    }
    return -1;
}

static int ensure_fb(struct drm_present *present, struct drm_present_buffer *buffer)
{
    if (buffer->fb) return 0;
    struct drm_mode_fb_cmd2 fb;
    memset(&fb, 0, sizeof(fb));
    fb.width = buffer->width;
    fb.height = buffer->height;
    fb.pixel_format = buffer->fourcc;
    fb.handles[0] = buffer->gem;
    fb.pitches[0] = buffer->pitch;
    if (xioctl(present->fd, DRM_IOCTL_MODE_ADDFB2, &fb) < 0) return -1;
    buffer->fb = fb.fb_id;
    return 0;
}

int drm_present_open(struct drm_present **out, const char *device)
{
    if (out == NULL) return -1;
    *out = NULL;
    struct drm_present *present = calloc(1, sizeof(*present));
    if (!present) return -1;
    present->fd = open(device != NULL ? device : "/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (present->fd < 0) goto fail;
    if (find_active(present) < 0) goto fail;
    if (xioctl(present->fd, DRM_IOCTL_SET_MASTER, NULL) < 0) goto fail;
    present->master = 1;
    *out = present;
    return 0;

fail:
    drm_present_close(present);
    return -1;
}

static struct drm_present_buffer *alloc_slot(struct drm_present *present)
{
    for (size_t i = 0; i < present->buffer_count; i++) {
        if (!present->buffers[i].used) return &present->buffers[i];
    }
    if (present->buffer_count >= DRM_PRESENT_MAX_BUFFERS) return NULL;
    return &present->buffers[present->buffer_count++];
}

int drm_present_alloc(struct drm_present *present, uint32_t width, uint32_t height,
                      uint32_t fourcc, struct drm_present_buffer **out)
{
    if (present == NULL || out == NULL) return -1;
    *out = NULL;
    struct drm_present_buffer *buffer = alloc_slot(present);
    if (buffer == NULL) return -1;
    if (width == 0) width = present->original_mode.hdisplay;
    if (height == 0) height = present->original_mode.vdisplay;
    if (fourcc == 0) fourcc = DRM_FORMAT_XRGB8888;
    memset(buffer, 0, sizeof(*buffer));
    buffer->dma_fd = -1;
    buffer->width = width;
    buffer->height = height;
    buffer->fourcc = fourcc;

    struct drm_mode_create_dumb dumb;
    memset(&dumb, 0, sizeof(dumb));
    dumb.width = width;
    dumb.height = height;
    dumb.bpp = 32;
    if (xioctl(present->fd, DRM_IOCTL_MODE_CREATE_DUMB, &dumb) < 0) return -1;
    buffer->gem = dumb.handle;
    buffer->pitch = dumb.pitch;
    buffer->size = dumb.size;

    struct drm_mode_map_dumb map;
    memset(&map, 0, sizeof(map));
    map.handle = dumb.handle;
    if (xioctl(present->fd, DRM_IOCTL_MODE_MAP_DUMB, &map) < 0) goto fail;
    buffer->map = mmap(NULL, buffer->size, PROT_READ | PROT_WRITE, MAP_SHARED,
                       present->fd, (off_t)map.offset);
    if (buffer->map == MAP_FAILED) {
        buffer->map = NULL;
        goto fail;
    }

    struct drm_prime_handle request = {
        .handle = dumb.handle,
        .flags = DRM_CLOEXEC | DRM_RDWR,
        .fd = -1,
    };
    if (xioctl(present->fd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &request) < 0) goto fail;
    buffer->dma_fd = request.fd;
    buffer->used = 1;
    *out = buffer;
    return 0;

fail:
    if (buffer->dma_fd >= 0) close(buffer->dma_fd);
    if (buffer->map) munmap(buffer->map, buffer->size);
    if (buffer->gem) {
        struct drm_mode_destroy_dumb release = { .handle = buffer->gem };
        (void)xioctl(present->fd, DRM_IOCTL_MODE_DESTROY_DUMB, &release);
    }
    memset(buffer, 0, sizeof(*buffer));
    buffer->dma_fd = -1;
    return -1;
}

int drm_present_import_fd(struct drm_present *present, int fd,
                          uint32_t width, uint32_t height,
                          uint32_t pitch, uint32_t fourcc,
                          struct drm_present_buffer **out)
{
    if (present == NULL || out == NULL || fd < 0) return -1;
    *out = NULL;
    struct drm_present_buffer *buffer = alloc_slot(present);
    if (buffer == NULL) return -1;
    if (fourcc == 0) fourcc = DRM_FORMAT_XRGB8888;
    memset(buffer, 0, sizeof(*buffer));
    buffer->dma_fd = dup(fd);
    if (buffer->dma_fd < 0) return -1;
    buffer->width = width;
    buffer->height = height;
    buffer->pitch = pitch;
    buffer->fourcc = fourcc;
    buffer->imported = 1;

    struct drm_prime_handle request = {
        .fd = fd,
        .flags = 0,
        .handle = 0,
    };
    if (xioctl(present->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &request) < 0) goto fail;
    buffer->gem = request.handle;
    buffer->used = 1;
    *out = buffer;
    return 0;

fail:
    if (buffer->dma_fd >= 0) close(buffer->dma_fd);
    memset(buffer, 0, sizeof(*buffer));
    buffer->dma_fd = -1;
    return -1;
}

int drm_present_submit(struct drm_present *present, struct drm_present_buffer *buffer)
{
    if (present == NULL || buffer == NULL || buffer->gem == 0) return -1;
    if (present->current_fb == buffer->fb && buffer->fb != 0) return 0;
    if (ensure_fb(present, buffer) < 0) return -1;
    if (present->current_fb == 0) {
        if (set_crtc(present, buffer->fb) < 0) return -1;
        present->changed = 1;
        present->current_fb = buffer->fb;
        return 0;
    }
    present->sequence++;
    struct drm_mode_crtc_page_flip flip;
    memset(&flip, 0, sizeof(flip));
    flip.crtc_id = present->crtc;
    flip.fb_id = buffer->fb;
    flip.flags = DRM_MODE_PAGE_FLIP_EVENT;
    flip.user_data = present->sequence;
    if (xioctl(present->fd, DRM_IOCTL_MODE_PAGE_FLIP, &flip) < 0) return -1;
    if (wait_flip(present, present->sequence) < 0) return -1;
    present->current_fb = buffer->fb;
    return 0;
}

int drm_present_fd(const struct drm_present *present)
{
    return present != NULL ? present->fd : -1;
}

uint32_t drm_present_width(const struct drm_present *present)
{
    return present != NULL ? present->original_mode.hdisplay : 0;
}

uint32_t drm_present_height(const struct drm_present *present)
{
    return present != NULL ? present->original_mode.vdisplay : 0;
}

static void destroy_buffer(struct drm_present *present, struct drm_present_buffer *buffer)
{
    if (buffer->fb) {
        uint32_t fb = buffer->fb;
        (void)xioctl(present->fd, DRM_IOCTL_MODE_RMFB, &fb);
    }
    if (buffer->dma_fd >= 0) close(buffer->dma_fd);
    if (buffer->map) munmap(buffer->map, buffer->size);
    if (buffer->gem) {
        if (buffer->imported) {
            struct drm_gem_close release = { .handle = buffer->gem };
            (void)xioctl(present->fd, DRM_IOCTL_GEM_CLOSE, &release);
        } else {
            struct drm_mode_destroy_dumb release = { .handle = buffer->gem };
            (void)xioctl(present->fd, DRM_IOCTL_MODE_DESTROY_DUMB, &release);
        }
    }
    memset(buffer, 0, sizeof(*buffer));
    buffer->dma_fd = -1;
}

int drm_present_release(struct drm_present *present, struct drm_present_buffer *buffer)
{
    if (present == NULL || buffer == NULL) return -1;
    if (buffer->fb != 0 && buffer->fb == present->current_fb) return -1;
    size_t index = (size_t)(buffer - present->buffers);
    if (index >= present->buffer_count) return -1;
    destroy_buffer(present, buffer);
    return 0;
}

size_t drm_present_buffer_count(const struct drm_present *present)
{
    if (present == NULL) return 0;
    size_t count = 0;
    for (size_t i = 0; i < present->buffer_count; i++) {
        if (present->buffers[i].used) count++;
    }
    return count;
}

void drm_present_close(struct drm_present *present)
{
    if (present == NULL) return;
    if (present->changed) {
        if (set_crtc(present, present->original_fb) == 0) {
            present->changed = 0;
            present->current_fb = 0;
        } else {
            fprintf(stderr, "DRM_PRESENT_RESTORE_FAIL errno=%d err=%s\n",
                    errno, strerror(errno));
        }
    }
    for (size_t i = 0; i < present->buffer_count; i++) {
        if (!present->buffers[i].used) continue;
        if (present->changed && present->buffers[i].fb == present->current_fb) {
            fprintf(stderr, "DRM_PRESENT_KEEP_CURRENT fb=%u\n",
                    present->buffers[i].fb);
            continue;
        }
        destroy_buffer(present, &present->buffers[i]);
    }
    present->buffer_count = 0;
    if (present->master) {
        (void)xioctl(present->fd, DRM_IOCTL_DROP_MASTER, NULL);
        present->master = 0;
    }
    free(present->connectors);
    if (present->fd >= 0) close(present->fd);
    free(present);
}
