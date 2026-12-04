// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 UniOHOS Contributors

#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int xioctl(int fd, unsigned long request, void *arg)
{
    int rc;
    do {
        rc = ioctl(fd, request, arg);
    } while (rc < 0 && errno == EINTR);
    return rc;
}

static void die(const char *what)
{
    fprintf(stderr, "drm-query: %s: %s\n", what, strerror(errno));
    exit(1);
}

static struct drm_mode_card_res get_resources(int fd)
{
    struct drm_mode_card_res res;
    memset(&res, 0, sizeof(res));
    if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        /* The first call may report EFAULT/ENOSPC while counts are zero. */
        if (errno != EFAULT && errno != ENOSPC) {
            die("DRM_IOCTL_MODE_GETRESOURCES(counts)");
        }
    }
    if (res.count_fbs) {
        res.fb_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_fbs, sizeof(uint32_t));
        if (!res.fb_id_ptr) die("calloc fb ids");
    }
    if (res.count_crtcs) {
        res.crtc_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_crtcs, sizeof(uint32_t));
        if (!res.crtc_id_ptr) die("calloc crtc ids");
    }
    if (res.count_connectors) {
        res.connector_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_connectors, sizeof(uint32_t));
        if (!res.connector_id_ptr) die("calloc connector ids");
    }
    if (res.count_encoders) {
        res.encoder_id_ptr = (uint64_t)(uintptr_t)calloc(res.count_encoders, sizeof(uint32_t));
        if (!res.encoder_id_ptr) die("calloc encoder ids");
    }
    if (xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        die("DRM_IOCTL_MODE_GETRESOURCES(ids)");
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
    if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) {
        if (errno != EFAULT && errno != ENOSPC) die("DRM_IOCTL_MODE_GETCONNECTOR(counts)");
    }
    if (conn.count_modes) {
        conn.modes_ptr = (uint64_t)(uintptr_t)calloc(conn.count_modes, sizeof(struct drm_mode_modeinfo));
        if (!conn.modes_ptr) die("calloc modes");
    }
    if (conn.count_props) {
        conn.props_ptr = (uint64_t)(uintptr_t)calloc(conn.count_props, sizeof(uint32_t));
        conn.prop_values_ptr = (uint64_t)(uintptr_t)calloc(conn.count_props, sizeof(uint64_t));
        if (!conn.props_ptr || !conn.prop_values_ptr) die("calloc props");
    }
    if (conn.count_encoders) {
        conn.encoders_ptr = (uint64_t)(uintptr_t)calloc(conn.count_encoders, sizeof(uint32_t));
        if (!conn.encoders_ptr) die("calloc connector encoders");
    }
    if (xioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) {
        die("DRM_IOCTL_MODE_GETCONNECTOR(data)");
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

static void print_connector(int fd, uint32_t id)
{
    struct drm_mode_get_connector conn = get_connector(fd, id);
    printf("CONNECTOR id=%u type=%u connection=%u encoder=%u mm=%ux%u modes=%u encoders=%u props=%u\n",
           id, conn.connector_type, conn.connection, conn.encoder_id,
           conn.mm_width, conn.mm_height, conn.count_modes,
           conn.count_encoders, conn.count_props);
    struct drm_mode_modeinfo *modes = (struct drm_mode_modeinfo *)(uintptr_t)conn.modes_ptr;
    for (uint32_t i = 0; i < conn.count_modes && i < 8; i++) {
        printf("  MODE %s %ux%u flags=%x type=%x clock=%d refresh=%d\n",
               modes[i].name, modes[i].hdisplay, modes[i].vdisplay,
               modes[i].flags, modes[i].type, modes[i].clock, modes[i].vrefresh);
    }
    if (conn.encoder_id) {
        struct drm_mode_get_encoder enc;
        memset(&enc, 0, sizeof(enc));
        enc.encoder_id = conn.encoder_id;
        if (xioctl(fd, DRM_IOCTL_MODE_GETENCODER, &enc) == 0) {
            printf("  ENCODER id=%u type=%u crtc=%u possible_crtcs=%x\n",
                   enc.encoder_id, enc.encoder_type, enc.crtc_id, enc.possible_crtcs);
            if (enc.crtc_id) {
                struct drm_mode_crtc crtc;
                memset(&crtc, 0, sizeof(crtc));
                crtc.crtc_id = enc.crtc_id;
                if (xioctl(fd, DRM_IOCTL_MODE_GETCRTC, &crtc) == 0) {
                    printf("  CRTC id=%u fb=%u x=%d y=%d mode_valid=%d gamma=%u\n",
                           crtc.crtc_id, crtc.fb_id, crtc.x, crtc.y,
                           crtc.mode_valid, crtc.gamma_size);
                    if (crtc.mode_valid) {
                        printf("  ACTIVE_MODE %s %ux%u clock=%d refresh=%d\n",
                               crtc.mode.name, crtc.mode.hdisplay,
                               crtc.mode.vdisplay, crtc.mode.clock,
                               crtc.mode.vrefresh);
                    }
                }
            }
        }
    }
    free_connector(&conn);
}

int main(void)
{
    int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (fd < 0) die("open /dev/dri/card0");
    struct drm_mode_card_res res = get_resources(fd);
    printf("DRM_QUERY_BEGIN fbs=%u crtcs=%u connectors=%u encoders=%u min=%ux%u max=%ux%u\n",
           res.count_fbs, res.count_crtcs, res.count_connectors, res.count_encoders,
           res.min_width, res.min_height, res.max_width, res.max_height);
    uint32_t *ids = (uint32_t *)(uintptr_t)res.connector_id_ptr;
    for (uint32_t i = 0; i < res.count_connectors; i++) {
        print_connector(fd, ids[i]);
    }
    free_resources(&res);
    close(fd);
    puts("DRM_QUERY_END");
    return 0;
}
