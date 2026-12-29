#ifndef SETTINGS_H
#define SETTINGS_H

#include <stddef.h>

#ifndef APP_DIR
#define APP_DIR "mass0:/eyetoycam"
#endif
#define SETTINGS_FILE APP_DIR "/settings.cfg"
#define RECORDINGS_DIR APP_DIR "/recordings"
#define TEMP_RECORDING_FILE RECORDINGS_DIR "/_recording_tmp.avi"
#define TEMP_THUMBNAIL_FILE RECORDINGS_DIR "/_recording_tmp.jpg"
#define THEME_COUNT 7

typedef enum {
    QUALITY_LOW = 0,
    QUALITY_MEDIUM = 1,
    QUALITY_HIGH = 2,
    QUALITY_COUNT = 3
} Quality;

typedef enum {
    NAME_AUTO = 0,
    NAME_ASK = 1,
    NAMING_COUNT = 2
} NamingMode;

typedef struct {
    Quality quality;
    NamingMode naming;
    int lang;
    int theme;
    unsigned int counter;
} Settings;

extern Settings g_settings;

void settings_defaults(void);
int settings_load(void);
int settings_save(void);
void settings_ensure_dirs(void);
unsigned int settings_next_number(void);
void settings_set_number(unsigned int number);
void settings_build_path(const char *name, char *out, size_t out_size);
void settings_thumbnail_path(const char *name, char *out, size_t out_size);
void settings_sanitize_name(const char *input, const char *fallback, char *out, size_t out_size);
void settings_quality_info(Quality quality, int *width, int *height, int *fps);

#endif
