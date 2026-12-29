#include <stdlib.h>
#include <string.h>

#include "avi.h"

static int write_bytes(FILE *file, const void *data, size_t size) {
    return size == 0 || fwrite(data, 1, size, file) == size;
}

static int write_u16(FILE *file, unsigned int value) {
    unsigned char data[2];
    data[0] = (unsigned char)(value & 0xff);
    data[1] = (unsigned char)((value >> 8) & 0xff);
    return write_bytes(file, data, sizeof(data));
}

static int write_u32(FILE *file, unsigned long value) {
    unsigned char data[4];
    data[0] = (unsigned char)(value & 0xff);
    data[1] = (unsigned char)((value >> 8) & 0xff);
    data[2] = (unsigned char)((value >> 16) & 0xff);
    data[3] = (unsigned char)((value >> 24) & 0xff);
    return write_bytes(file, data, sizeof(data));
}

static int write_fourcc(FILE *file, const char *value) {
    return write_bytes(file, value, 4);
}

static unsigned int read_u32(const unsigned char *data) {
    return (unsigned int)data[0] |
           ((unsigned int)data[1] << 8) |
           ((unsigned int)data[2] << 16) |
           ((unsigned int)data[3] << 24);
}

static int patch_u32(FILE *file, long offset, unsigned long value) {
    if (fseek(file, offset, SEEK_SET) != 0) return 0;
    return write_u32(file, value);
}

static long position(FILE *file) {
    return ftell(file);
}

static int write_avih(AviWriter *writer) {
    FILE *file = writer->file;
    int i;
    if (!write_fourcc(file, "avih") || !write_u32(file, 56)) return 0;
    if (!write_u32(file, 1000000u / writer->fps) ||
        !write_u32(file, 0) || !write_u32(file, 0)) return 0;
    writer->avih_flags_offset = position(file);
    if (!write_u32(file, 0)) return 0;
    writer->avih_frames_offset = position(file);
    if (!write_u32(file, 0) || !write_u32(file, 0) || !write_u32(file, 1) ||
        !write_u32(file, 512 * 1024) || !write_u32(file, writer->width) ||
        !write_u32(file, writer->height)) return 0;
    for (i = 0; i < 4; i++) {
        if (!write_u32(file, 0)) return 0;
    }
    return 1;
}

static int write_strh(AviWriter *writer) {
    FILE *file = writer->file;
    if (!write_fourcc(file, "strh") || !write_u32(file, 56)) return 0;
    if (!write_fourcc(file, "vids") || !write_fourcc(file, "MJPG") ||
        !write_u32(file, 0) || !write_u16(file, 0) || !write_u16(file, 0) ||
        !write_u32(file, 0) || !write_u32(file, 1) || !write_u32(file, writer->fps) ||
        !write_u32(file, 0)) return 0;
    writer->strh_length_offset = position(file);
    if (!write_u32(file, 0) || !write_u32(file, 512 * 1024) ||
        !write_u32(file, 0xffffffffu) || !write_u32(file, 0) ||
        !write_u16(file, 0) || !write_u16(file, 0) ||
        !write_u16(file, writer->width) || !write_u16(file, writer->height)) return 0;
    return 1;
}

static int write_strf(AviWriter *writer) {
    FILE *file = writer->file;
    if (!write_fourcc(file, "strf") || !write_u32(file, 40) ||
        !write_u32(file, 40) || !write_u32(file, writer->width) ||
        !write_u32(file, writer->height) || !write_u16(file, 1) ||
        !write_u16(file, 24) || !write_fourcc(file, "MJPG") ||
        !write_u32(file, writer->width * writer->height * 3) ||
        !write_u32(file, 0) || !write_u32(file, 0) ||
        !write_u32(file, 0) || !write_u32(file, 0)) return 0;
    return 1;
}

int avi_writer_start(AviWriter *writer, const char *path, unsigned int width, unsigned int height, unsigned int fps) {
    long hdrl_end;
    long strl_end;
    memset(writer, 0, sizeof(*writer));
    if (!path || !width || !height || !fps) return 0;
    writer->file = fopen(path, "wb");
    if (!writer->file) return 0;
    snprintf(writer->path, sizeof(writer->path), "%s", path);
    writer->width = width;
    writer->height = height;
    writer->fps = fps;
    if (!write_fourcc(writer->file, "RIFF")) goto fail;
    writer->riff_size_offset = position(writer->file);
    if (!write_u32(writer->file, 0) || !write_fourcc(writer->file, "AVI ") ||
        !write_fourcc(writer->file, "LIST")) goto fail;
    writer->hdrl_size_offset = position(writer->file);
    if (!write_u32(writer->file, 0) || !write_fourcc(writer->file, "hdrl") ||
        !write_avih(writer) || !write_fourcc(writer->file, "LIST")) goto fail;
    writer->strl_size_offset = position(writer->file);
    if (!write_u32(writer->file, 0) || !write_fourcc(writer->file, "strl") ||
        !write_strh(writer) || !write_strf(writer)) goto fail;
    strl_end = position(writer->file);
    if (!patch_u32(writer->file, writer->strl_size_offset,
                   (unsigned long)(strl_end - (writer->strl_size_offset + 4)))) goto fail;
    if (fseek(writer->file, 0, SEEK_END) != 0) goto fail;
    hdrl_end = position(writer->file);
    if (!patch_u32(writer->file, writer->hdrl_size_offset,
                   (unsigned long)(hdrl_end - (writer->hdrl_size_offset + 4)))) goto fail;
    if (fseek(writer->file, 0, SEEK_END) != 0 ||
        !write_fourcc(writer->file, "LIST")) goto fail;
    writer->movi_size_offset = position(writer->file);
    if (!write_u32(writer->file, 0xffffffffu) || !write_fourcc(writer->file, "movi")) goto fail;
    writer->movi_fourcc_offset = position(writer->file) - 4;
    writer->movi_data_offset = position(writer->file);
    return 1;
fail:
    writer->error = 1;
    avi_writer_abort(writer);
    return 0;
}

int avi_writer_write_frame(AviWriter *writer, const void *data, size_t size) {
    static const unsigned char padding = 0;
    if (!writer->file || writer->error || size > 0xffffffffu) return 0;
    if (!write_fourcc(writer->file, "00dc") || !write_u32(writer->file, (unsigned long)size) ||
        !write_bytes(writer->file, data, size)) {
        writer->error = 1;
        return 0;
    }
    if ((size & 1) && !write_bytes(writer->file, &padding, 1)) {
        writer->error = 1;
        return 0;
    }
    writer->frames++;
    if (size > writer->max_frame_size) writer->max_frame_size = (unsigned int)size;
    return 1;
}

int avi_writer_finish(AviWriter *writer) {
    FILE *scan = NULL;
    FILE *index = NULL;
    long movi_end;
    long final_size;
    long index_size_offset = 0;
    int ok = 1;
    if (!writer->file) return 0;
    movi_end = position(writer->file);
    if (fflush(writer->file) != 0) ok = 0;
    scan = fopen(writer->path, "rb");
    index = fopen(writer->path, "r+b");
    if (!scan || !index || fseek(scan, writer->movi_data_offset, SEEK_SET) != 0) ok = 0;
    if (index && fseek(index, 0, SEEK_END) != 0) ok = 0;
    if (ok && index) {
        if (!write_fourcc(index, "idx1")) ok = 0;
        index_size_offset = position(index);
        if (!write_u32(index, 0)) ok = 0;
    }
    while (ok) {
        long chunk_start = position(scan);
        unsigned char header[8];
        unsigned char entry[16];
        unsigned int chunk_size;
        long next;
        if (chunk_start >= movi_end) break;
        if (fread(header, 1, sizeof(header), scan) != sizeof(header)) {
            ok = 0;
            break;
        }
        chunk_size = read_u32(header + 4);
        memcpy(entry, header, 4);
        entry[4] = 0x10;
        entry[5] = 0;
        entry[6] = 0;
        entry[7] = 0;
        entry[8] = (unsigned char)((chunk_start - writer->movi_fourcc_offset) & 0xff);
        entry[9] = (unsigned char)(((chunk_start - writer->movi_fourcc_offset) >> 8) & 0xff);
        entry[10] = (unsigned char)(((chunk_start - writer->movi_fourcc_offset) >> 16) & 0xff);
        entry[11] = (unsigned char)(((chunk_start - writer->movi_fourcc_offset) >> 24) & 0xff);
        entry[12] = header[4];
        entry[13] = header[5];
        entry[14] = header[6];
        entry[15] = header[7];
        if (!write_bytes(index, entry, sizeof(entry))) {
            ok = 0;
            break;
        }
        next = chunk_start + 8 + (long)chunk_size + (long)(chunk_size & 1);
        if (next > movi_end || fseek(scan, next, SEEK_SET) != 0) {
            ok = 0;
            break;
        }
    }
    if (index && ok) {
        long index_end = position(index);
        if (!patch_u32(index, index_size_offset,
                       (unsigned long)(index_end - (index_size_offset + 4)))) ok = 0;
    }
    if (scan) fclose(scan);
    if (index && fclose(index) != 0) ok = 0;
    if (fseek(writer->file, 0, SEEK_END) != 0) ok = 0;
    final_size = position(writer->file);
    if (!patch_u32(writer->file, writer->riff_size_offset, (unsigned long)(final_size - 8)) ||
        !patch_u32(writer->file, writer->avih_flags_offset, 0x10) ||
        !patch_u32(writer->file, writer->avih_frames_offset, writer->frames) ||
        !patch_u32(writer->file, writer->strh_length_offset, writer->frames) ||
        !patch_u32(writer->file, writer->movi_size_offset,
                   (unsigned long)(movi_end - (writer->movi_size_offset + 4)))) ok = 0;
    if (fclose(writer->file) != 0) ok = 0;
    writer->file = NULL;
    if (!ok) writer->error = 1;
    return ok && !writer->error;
}

void avi_writer_abort(AviWriter *writer) {
    if (writer->file) fclose(writer->file);
    writer->file = NULL;
}

static int read_bytes(FILE *file, void *data, size_t size) {
    return size == 0 || fread(data, 1, size, file) == size;
}

static int skip_bytes(FILE *file, long amount) {
    return amount >= 0 && fseek(file, amount, SEEK_CUR) == 0;
}

static int parse_hdrl(AviReader *reader, long size) {
    unsigned char *data;
    long offset = 0;
    int found = 0;
    if (size <= 0 || size > 65536) return 0;
    data = malloc((size_t)size);
    if (!data) return 0;
    if (!read_bytes(reader->file, data, (size_t)size)) {
        free(data);
        return 0;
    }
    while (offset + 8 <= size) {
        unsigned int chunk_size = read_u32(data + offset + 4);
        if (offset + 8 + (long)chunk_size > size) break;
        if (memcmp(data + offset, "avih", 4) == 0 && chunk_size >= 56) {
            unsigned int microseconds = read_u32(data + offset + 8);
            reader->total_frames = read_u32(data + offset + 8 + 16);
            reader->width = read_u32(data + offset + 8 + 32);
            reader->height = read_u32(data + offset + 8 + 36);
            reader->fps = microseconds ? 1000000u / microseconds : 0;
            found = 1;
        }
        offset += 8 + (long)chunk_size + (long)(chunk_size & 1);
    }
    free(data);
    return found;
}

int avi_reader_open(AviReader *reader, const char *path) {
    unsigned char header[12];
    memset(reader, 0, sizeof(*reader));
    reader->file = fopen(path, "rb");
    if (!reader->file) return 0;
    if (!read_bytes(reader->file, header, sizeof(header)) ||
        memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "AVI ", 4) != 0) {
        avi_reader_close(reader);
        return 0;
    }
    for (;;) {
        long chunk_start = position(reader->file);
        unsigned char chunk_header[8];
        unsigned int chunk_size;
        long data_start;
        if (!read_bytes(reader->file, chunk_header, sizeof(chunk_header))) break;
        chunk_size = read_u32(chunk_header + 4);
        data_start = position(reader->file);
        if (memcmp(chunk_header, "LIST", 4) == 0) {
            char list_type[4];
            if (!read_bytes(reader->file, list_type, sizeof(list_type))) break;
            if (memcmp(list_type, "hdrl", 4) == 0) {
                if (!parse_hdrl(reader, (long)chunk_size - 4)) {
                    avi_reader_close(reader);
                    return 0;
                }
                if (!skip_bytes(reader->file, (long)(chunk_size & 1))) break;
            } else {
                if (memcmp(list_type, "movi", 4) == 0) {
                    reader->movi_fourcc_offset = data_start - 4;
                    reader->movi_data_offset = position(reader->file);
                    reader->movi_end = chunk_start + 8 + (long)chunk_size;
                    if (!reader->width || !reader->height || !reader->fps) {
                        avi_reader_close(reader);
                        return 0;
                    }
                    return 1;
                }
                if (!skip_bytes(reader->file, (long)chunk_size - 4 + (long)(chunk_size & 1))) break;
            }
        } else {
            if (!skip_bytes(reader->file, (long)chunk_size + (long)(chunk_size & 1))) break;
        }
    }
    avi_reader_close(reader);
    return 0;
}

int avi_reader_next_frame(AviReader *reader, void *buffer, size_t capacity, size_t *frame_size) {
    if (!reader->file) return -1;
    while (position(reader->file) < reader->movi_end) {
        long chunk_start = position(reader->file);
        unsigned char header[8];
        unsigned int chunk_size;
        int is_video;
        if (!read_bytes(reader->file, header, sizeof(header))) return -1;
        chunk_size = read_u32(header + 4);
        is_video = memcmp(header, "00dc", 4) == 0 || memcmp(header, "00db", 4) == 0;
        if (chunk_start < 0 || reader->movi_end < chunk_start + 8) return -1;
        {
            long remaining = reader->movi_end - chunk_start - 8;
            if ((unsigned long)chunk_size > (unsigned long)remaining ||
                ((chunk_size & 1) && (unsigned long)chunk_size + 1 > (unsigned long)remaining)) return -1;
        }
        if (is_video && chunk_size <= capacity) {
            if (!read_bytes(reader->file, buffer, chunk_size)) return -1;
            *frame_size = chunk_size;
            if ((chunk_size & 1) && !skip_bytes(reader->file, 1)) return -1;
            return 1;
        }
        if (!skip_bytes(reader->file, (long)chunk_size + (long)(chunk_size & 1))) return -1;
    }
    return 0;
}

void avi_reader_close(AviReader *reader) {
    if (reader->file) fclose(reader->file);
    reader->file = NULL;
}
