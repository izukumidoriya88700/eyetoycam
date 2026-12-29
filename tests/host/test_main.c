#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "avi.h"
#include "i18n.h"
#include "keyboard.h"
#include "settings.h"

static int failures;
static int checks;

#define CHECK(condition) do { \
    checks++; \
    if (!(condition)) { \
        failures++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    } \
} while (0)

static unsigned int read_u32(const unsigned char *data) {
    return (unsigned int)data[0] | ((unsigned int)data[1] << 8) |
           ((unsigned int)data[2] << 16) | ((unsigned int)data[3] << 24);
}

static void test_settings(void) {
    char path[256];
    char name[64];
    settings_defaults();
    CHECK(g_settings.quality == QUALITY_MEDIUM);
    CHECK(g_settings.naming == NAME_AUTO);
    CHECK(g_settings.lang == LANG_EN);
    CHECK(g_settings.theme == 0);
    CHECK(!settings_load());

    g_settings.quality = QUALITY_HIGH;
    g_settings.naming = NAME_ASK;
    g_settings.lang = LANG_FR;
    g_settings.theme = 6;
    g_settings.counter = 42;
    CHECK(settings_save());
    settings_defaults();
    CHECK(settings_load());
    CHECK(g_settings.quality == QUALITY_HIGH);
    CHECK(g_settings.naming == NAME_ASK);
    CHECK(g_settings.lang == LANG_FR);
    CHECK(g_settings.theme == 6);
    CHECK(g_settings.counter == 42);

    settings_set_number(1);
    snprintf(path, sizeof(path), RECORDINGS_DIR "/Video #1.avi");
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) fclose(file);
    CHECK(settings_next_number() == 2);
    settings_set_number(7);
    CHECK(g_settings.counter == 7);

    settings_sanitize_name("a/b:c*?\"", "Video #9", name, sizeof(name));
    CHECK(strcmp(name, "abc") == 0);
    settings_sanitize_name(" /// ", "Video #9", name, sizeof(name));
    CHECK(strcmp(name, "Video #9") == 0);
    settings_build_path("hello", path, sizeof(path));
    CHECK(strstr(path, "hello.avi") != NULL);
    settings_thumbnail_path("hello", path, sizeof(path));
    CHECK(strstr(path, "hello.jpg") != NULL);

    {
        int width = 0;
        int height = 0;
        int fps = 0;
        settings_quality_info(QUALITY_LOW, &width, &height, &fps);
        CHECK(width == 160 && height == 120 && fps == 15);
        settings_quality_info(QUALITY_MEDIUM, &width, &height, &fps);
        CHECK(width == 320 && height == 240 && fps == 15);
        settings_quality_info(QUALITY_HIGH, &width, &height, &fps);
        CHECK(width == 640 && height == 480 && fps == 10);
    }
}

static void test_i18n(void) {
    int lang;
    int string;
    for (lang = 0; lang < LANG_COUNT; lang++) {
        const Language *language = i18n_language((Lang)lang);
        CHECK(language != NULL);
        CHECK(language->native_name[0] != 0);
        for (string = 0; string < STR_COUNT; string++) {
            CHECK(language->str[string] != NULL && language->str[string][0] != 0);
        }
    }
    CHECK(i18n_language((Lang)99) == i18n_language(LANG_EN));
    CHECK(strcmp(i18n_language(LANG_FR)->native_name, "Français") == 0);
}

static void test_keyboard(void) {
    CHECK(keyboard_char(KB_QWERTY, 0, 0, false) == '1');
    CHECK(keyboard_char(KB_QWERTY, 1, 0, false) == 'q');
    CHECK(keyboard_char(KB_QWERTY, 1, 0, true) == 'Q');
    CHECK(keyboard_char(KB_QWERTY, 3, 6, false) == 'm');
    CHECK(keyboard_char(KB_QWERTY, 3, 7, false) == -1);
    CHECK(keyboard_char(KB_AZERTY, 1, 0, false) == 'a');
    CHECK(keyboard_char(KB_AZERTY, 1, 1, false) == 'z');
    CHECK(keyboard_char(KB_AZERTY, 2, 0, false) == 'q');
    CHECK(keyboard_char(KB_AZERTY, 3, 5, false) == 'n');
    CHECK(keyboard_special(4, 0) == KB_SHIFT);
    CHECK(keyboard_special(4, 9) == KB_BACKSPACE);
    CHECK(keyboard_special(5, 0) == KB_SPACE);
    CHECK(keyboard_special(5, 6) == KB_OK);
    CHECK(keyboard_special(5, 8) == KB_CANCEL);
    CHECK(keyboard_special(0, 0) == KB_NONE);
}

static void test_avi(void) {
    const char *path = "/tmp/eyetoycam-host-test/test.avi";
    const unsigned char first[] = {1, 2, 3, 4, 5};
    const unsigned char second[] = {6, 7};
    unsigned char buffer[32];
    size_t frame_size = 0;
    AviWriter writer;
    AviReader reader;
    FILE *file;
    long file_size;
    unsigned int riff_size;
    int found_index = 0;
    long i;

    CHECK(avi_writer_start(&writer, path, 320, 240, 15));
    CHECK(avi_writer_write_frame(&writer, first, sizeof(first)));
    CHECK(avi_writer_write_frame(&writer, second, sizeof(second)));
    CHECK(avi_writer_finish(&writer));

    CHECK(avi_reader_open(&reader, path));
    CHECK(reader.width == 320);
    CHECK(reader.height == 240);
    CHECK(reader.fps == 15);
    CHECK(reader.total_frames == 2);
    CHECK(avi_reader_next_frame(&reader, buffer, sizeof(buffer), &frame_size) == 1);
    CHECK(frame_size == sizeof(first));
    CHECK(memcmp(buffer, first, sizeof(first)) == 0);
    CHECK(avi_reader_next_frame(&reader, buffer, sizeof(buffer), &frame_size) == 1);
    CHECK(frame_size == sizeof(second));
    CHECK(memcmp(buffer, second, sizeof(second)) == 0);
    CHECK(avi_reader_next_frame(&reader, buffer, sizeof(buffer), &frame_size) == 0);
    avi_reader_close(&reader);

    file = fopen(path, "rb");
    CHECK(file != NULL);
    if (!file) return;
    fseek(file, 0, SEEK_END);
    file_size = ftell(file);
    fseek(file, 4, SEEK_SET);
    {
        unsigned char data[4];
        CHECK(fread(data, 1, 4, file) == 4);
        riff_size = read_u32(data);
    }
    CHECK(riff_size == (unsigned int)(file_size - 8));
    fseek(file, 0, SEEK_SET);
    for (i = 0; i + 4 <= file_size; i++) {
        char tag[4];
        if (fread(tag, 1, 4, file) != 4) break;
        if (memcmp(tag, "idx1", 4) == 0) {
            found_index = 1;
            break;
        }
    }
    CHECK(found_index);
    if (found_index) {
        long index_position = ftell(file) - 4;
        unsigned char index_data[40];
        fseek(file, index_position, SEEK_SET);
        CHECK(fread(index_data, 1, sizeof(index_data), file) == sizeof(index_data));
        CHECK(read_u32(index_data + 4) == 32);
        CHECK(memcmp(index_data + 8, "00dc", 4) == 0);
        CHECK(read_u32(index_data + 16) == 4);
        CHECK(read_u32(index_data + 20) == 5);
        CHECK(memcmp(index_data + 24, "00dc", 4) == 0);
        CHECK(read_u32(index_data + 32) == 18);
        CHECK(read_u32(index_data + 36) == 2);
    }
    fclose(file);
}

int main(void) {
    test_settings();
    test_i18n();
    test_keyboard();
    test_avi();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
