#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <jpeglib.h>

#include "jpeg.h"

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
} JpegError;

static void jpeg_error_exit(j_common_ptr info) {
    JpegError *error = (JpegError *)info->err;
    longjmp(error->jump, 1);
}

int jpeg_decode_frame(const void *data, size_t size, JpegImage *image) {
    struct jpeg_decompress_struct decoder;
    JpegError error;
    unsigned char *volatile pixels = NULL;
    volatile int result = 0;
    image->pixels = NULL;
    image->width = 0;
    image->height = 0;
    decoder.err = jpeg_std_error(&error.pub);
    error.pub.error_exit = jpeg_error_exit;
    if (setjmp(error.jump)) {
        jpeg_destroy_decompress(&decoder);
        free(pixels);
        return 0;
    }
    jpeg_create_decompress(&decoder);
    jpeg_mem_src(&decoder, (void *)data, (unsigned long)size);
    if (jpeg_read_header(&decoder, TRUE) != JPEG_HEADER_OK) goto done;
    decoder.out_color_space = JCS_RGB;
    if (!jpeg_start_decompress(&decoder)) goto done;
    if (decoder.output_width == 0 || decoder.output_height == 0 || decoder.output_components != 3) goto done;
    pixels = malloc((size_t)decoder.output_width * decoder.output_height * 3);
    if (!pixels) goto done;
    while (decoder.output_scanline < decoder.output_height) {
        JSAMPROW row = pixels + (size_t)decoder.output_scanline * decoder.output_width * 3;
        if (jpeg_read_scanlines(&decoder, &row, 1) != 1) goto done;
    }
    if (!jpeg_finish_decompress(&decoder)) goto done;
    image->pixels = pixels;
    image->width = (int)decoder.output_width;
    image->height = (int)decoder.output_height;
    pixels = NULL;
    result = 1;
done:
    jpeg_destroy_decompress(&decoder);
    free(pixels);
    return result;
}

void jpeg_image_free(JpegImage *image) {
    free(image->pixels);
    image->pixels = NULL;
    image->width = 0;
    image->height = 0;
}
