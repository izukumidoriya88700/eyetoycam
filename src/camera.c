#include <kernel.h>
#include <delaythread.h>
#include <malloc.h>
#include <ps2cam_rpc.h>
#include <string.h>

#include "camera.h"

#define CAMERA_FRAME_CAPACITY (512 * 1024)
#define CAMERA_WAIT_ATTEMPTS 5000

static int wait_for_camera(Camera *camera) {
    int attempt;
    for (attempt = 0; attempt < CAMERA_WAIT_ATTEMPTS; attempt++) {
        if (PS2CamGetDeviceCount() > 0) {
            camera->handle = PS2CamOpenDevice(0);
            if (camera->handle >= 0) {
                int status;
                int status_attempt;
                for (status_attempt = 0; status_attempt < CAMERA_WAIT_ATTEMPTS; status_attempt++) {
                    status = PS2CamGetDeviceStatus(camera->handle);
                    if (status == CAM_STATUS_CONNECTEDREADY) return 1;
                    if (status == CAM_STATUS_NOTCONNECTED) break;
                    DelayThread(1000);
                }
            }
        }
        DelayThread(1000);
    }
    return 0;
}

int camera_open(Camera *camera, Quality quality) {
    PS2CAM_DEVICE_CONFIG config;
    memset(camera, 0, sizeof(*camera));
    camera->handle = -1;
    settings_quality_info(quality, &camera->width, &camera->height, &camera->fps);
    if (PS2CamInit(0) < 0) goto fail;
    if (!wait_for_camera(camera)) goto fail;
    if (PS2CamSetDeviceBandwidth(camera->handle, 4) < 0) goto fail;
    memset(&config, 0, sizeof(config));
    config.ssize = sizeof(config);
    config.mask = CAM_CONFIG_MASK_DIMENSION | CAM_CONFIG_MASK_FRAMERATE;
    config.width = (unsigned short)camera->width;
    config.height = (unsigned short)camera->height;
    config.framerate = (unsigned short)camera->fps;
    if (PS2CamSetDeviceConfig(camera->handle, &config) < 0) goto fail;
    camera->frame = memalign(64, CAMERA_FRAME_CAPACITY);
    if (!camera->frame) goto fail;
    camera->frame_capacity = CAMERA_FRAME_CAPACITY;
    return 1;
fail:
    camera_close(camera);
    return 0;
}

int camera_read_frame(Camera *camera, size_t *frame_size) {
    int result;
    if (!camera->frame) return -1;
    result = PS2CamExtractFrame(camera->handle, (char *)camera->frame, (int)camera->frame_capacity);
    if (result < 0) return -1;
    if (result == 0) return 0;
    *frame_size = (size_t)result;
    return 1;
}

void camera_close(Camera *camera) {
    if (camera->handle >= 0) PS2CamCloseDevice(camera->handle);
    if (camera->frame) free(camera->frame);
    camera->frame = NULL;
    camera->handle = -1;
}
