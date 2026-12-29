#ifndef AVI_H
#define AVI_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    FILE *file;
    char path[256];
    unsigned int width;
    unsigned int height;
    unsigned int fps;
    unsigned int frames;
    unsigned int max_frame_size;
    long riff_size_offset;
    long hdrl_size_offset;
    long strl_size_offset;
    long movi_size_offset;
    long movi_fourcc_offset;
    long movi_data_offset;
    long avih_flags_offset;
    long avih_frames_offset;
    long strh_length_offset;
    int error;
} AviWriter;

typedef struct {
    FILE *file;
    unsigned int width;
    unsigned int height;
    unsigned int fps;
    unsigned int total_frames;
    long movi_fourcc_offset;
    long movi_data_offset;
    long movi_end;
} AviReader;

int avi_writer_start(AviWriter *writer, const char *path, unsigned int width, unsigned int height, unsigned int fps);
int avi_writer_write_frame(AviWriter *writer, const void *data, size_t size);
int avi_writer_finish(AviWriter *writer);
void avi_writer_abort(AviWriter *writer);

int avi_reader_open(AviReader *reader, const char *path);
int avi_reader_next_frame(AviReader *reader, void *buffer, size_t capacity, size_t *frame_size);
void avi_reader_close(AviReader *reader);

#endif
