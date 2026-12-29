#ifndef JPEG_H
#define JPEG_H

#include <stddef.h>

typedef struct {
    unsigned char *pixels;
    int width;
    int height;
} JpegImage;

int jpeg_decode_frame(const void *data, size_t size, JpegImage *image);
void jpeg_image_free(JpegImage *image);

#endif
