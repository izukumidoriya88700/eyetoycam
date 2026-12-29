#ifndef CAMERA_H
#define CAMERA_H

#include <stddef.h>

#include "settings.h"

typedef struct {
    int handle;
    int width;
    int height;
    int fps;
    unsigned char *frame;
    size_t frame_capacity;
} Camera;

int camera_open(Camera *camera, Quality quality);
int camera_read_frame(Camera *camera, size_t *frame_size);
void camera_close(Camera *camera);

#endif
