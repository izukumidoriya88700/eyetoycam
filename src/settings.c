#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "settings.h"
#include "i18n.h"

Settings g_settings;

static int file_exists(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

void settings_defaults(void) {
    g_settings.quality = QUALITY_MEDIUM;
    g_settings.naming = NAME_AUTO;
    g_settings.lang = LANG_EN;
    g_settings.theme = 0;
    g_settings.counter = 0;
}

static int parse_settings(const char *path, Settings *settings) {
    FILE *file = fopen(path, "r");
    char line[96];
    int recognized = 0;
    int value;
    unsigned int counter_value;
    if (!file) return 0;
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "quality=%d", &value) == 1 && value >= 0 && value < QUALITY_COUNT) {
            settings->quality = (Quality)value;
            recognized++;
        } else if (sscanf(line, "naming=%d", &value) == 1 && value >= 0 && value < NAMING_COUNT) {
            settings->naming = (NamingMode)value;
            recognized++;
        } else if (sscanf(line, "lang=%d", &value) == 1 && value >= 0 && value < LANG_COUNT) {
            settings->lang = value;
            recognized++;
        } else if (sscanf(line, "theme=%d", &value) == 1 && value >= 0 && value < THEME_COUNT) {
            settings->theme = value;
            recognized++;
        } else if (sscanf(line, "counter=%u", &counter_value) == 1) {
            settings->counter = counter_value;
            recognized++;
        }
    }
    fclose(file);
    return recognized;
}

int settings_load(void) {
    Settings loaded = g_settings;
    if (parse_settings(SETTINGS_FILE, &loaded) <= 0) return 0;
    g_settings = loaded;
    return 1;
}

void settings_ensure_dirs(void) {
    mkdir(APP_DIR, 0777);
    mkdir(RECORDINGS_DIR, 0777);
}

static int write_verified_settings(void) {
    char temporary[256];
    FILE *file;
    Settings check = g_settings;
    int ok;
    snprintf(temporary, sizeof(temporary), "%s.tmp", SETTINGS_FILE);
    file = fopen(temporary, "w");
    if (!file) return 0;
    ok = fprintf(file, "quality=%d\n", (int)g_settings.quality) > 0 &&
         fprintf(file, "naming=%d\n", (int)g_settings.naming) > 0 &&
         fprintf(file, "lang=%d\n", g_settings.lang) > 0 &&
         fprintf(file, "theme=%d\n", g_settings.theme) > 0 &&
         fprintf(file, "counter=%u\n", g_settings.counter) > 0;
    if (fclose(file) != 0) ok = 0;
    if (!ok) {
        remove(temporary);
        return 0;
    }
    remove(SETTINGS_FILE);
    if (rename(temporary, SETTINGS_FILE) != 0) {
        remove(temporary);
        return 0;
    }
    return parse_settings(SETTINGS_FILE, &check) == 5;
}

int settings_save(void) {
    settings_ensure_dirs();
    return write_verified_settings();
}

unsigned int settings_next_number(void) {
    char path[256];
    char thumbnail[256];
    unsigned int number = g_settings.counter + 1;
    for (;;) {
        snprintf(path, sizeof(path), RECORDINGS_DIR "/Video #%u.avi", number);
        snprintf(thumbnail, sizeof(thumbnail), RECORDINGS_DIR "/Video #%u.jpg", number);
        if (!file_exists(path) && !file_exists(thumbnail)) break;
        number++;
    }
    return number;
}

void settings_set_number(unsigned int number) {
    g_settings.counter = number;
}

void settings_build_path(const char *name, char *out, size_t out_size) {
    snprintf(out, out_size, RECORDINGS_DIR "/%s.avi", name);
}

void settings_thumbnail_path(const char *name, char *out, size_t out_size) {
    snprintf(out, out_size, RECORDINGS_DIR "/%s.jpg", name);
}

void settings_sanitize_name(const char *input, const char *fallback, char *out, size_t out_size) {
    size_t length = 0;
    size_t i;
    if (!out_size) return;
    for (i = 0; input[i] && length + 1 < out_size; i++) {
        unsigned char c = (unsigned char)input[i];
        if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '?' || c == '*' ||
            c == '"' || c == '<' || c == '>' || c == '|') continue;
        out[length++] = (char)c;
    }
    while (length > 0 && out[length - 1] == ' ') length--;
    out[length] = 0;
    if (length == 0) snprintf(out, out_size, "%s", fallback);
}

void settings_quality_info(Quality quality, int *width, int *height, int *fps) {
    if (quality == QUALITY_LOW) {
        *width = 160;
        *height = 120;
        *fps = 15;
    } else if (quality == QUALITY_HIGH) {
        *width = 640;
        *height = 480;
        *fps = 10;
    } else {
        *width = 320;
        *height = 240;
        *fps = 15;
    }
}
