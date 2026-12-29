#include <dirent.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "app.h"
#include "avi.h"
#include "camera.h"
#include "i18n.h"
#include "jpeg.h"
#include "keyboard.h"
#include "ps2.h"
#include "settings.h"
#include "ui.h"

#define MAX_FILES 128
#define MAX_NAME_LENGTH 24
#define MEDIA_CAPACITY (512 * 1024)
#define GALLERY_PAGE 6

typedef enum {
    APP_MENU,
    APP_RECORD_PREVIEW,
    APP_RECORD_COUNTDOWN,
    APP_RECORDING,
    APP_NAME,
    APP_GALLERY,
    APP_PLAYER,
    APP_SETTINGS,
    APP_QUIT
} AppState;

typedef struct {
    Ui ui;
    AppState state;
    const Language *language;
    const UiTheme *theme;
    int menu_selection;
    int settings_selection;
    int gallery_selection;
    int gallery_top;
    int gallery_count;
    char gallery_files[MAX_FILES][256];
    int storage_ok;
    int save_found;
    int camera_failed;
    Camera camera;
    int camera_is_open;
    SDL_Texture *camera_texture;
    int camera_texture_width;
    int camera_texture_height;
    SDL_Texture *screen_texture;
    SDL_Texture *overlay_texture;
    char overlay_text[64];
    unsigned char *media_buffer;
    AviWriter writer;
    int writer_active;
    Uint32 countdown_started;
    Uint32 recording_started;
    int countdown_value;
    int name_number;
    char name_input[MAX_NAME_LENGTH + 1];
    int name_length;
    int name_row;
    int name_col;
    int name_shift;
    char current_file[256];
    AviReader player;
    int player_active;
    SDL_Texture *player_texture;
    int player_width;
    int player_height;
    int player_fps;
    int player_frame;
    Uint32 player_next_frame;
    char message[160];
    Uint32 message_until;
    int quit;
} App;

static const char *tr(const App *app, StrId id) {
    return app->language->str[id];
}

static void app_rebuild(App *app);

static void app_message(App *app, const char *text, unsigned int duration) {
    snprintf(app->message, sizeof(app->message), "%s", text);
    app->message_until = SDL_GetTicks() + duration;
}

static int app_write_file(const char *path, const void *data, size_t size) {
    FILE *file = fopen(path, "wb");
    int ok;
    if (!file) return 0;
    ok = fwrite(data, 1, size, file) == size;
    if (fclose(file) != 0) ok = 0;
    return ok;
}

static void app_remove_temp(App *app) {
    (void)app;
    remove(TEMP_RECORDING_FILE);
    remove(TEMP_THUMBNAIL_FILE);
}

static void app_default_name(App *app, char *out, size_t out_size) {
    app->name_number = (int)settings_next_number();
    snprintf(out, out_size, "%s #%d", tr(app, STR_VIDEO), app->name_number);
}

static int app_path_exists(const char *path) {
    struct stat info;
    return stat(path, &info) == 0;
}

static int app_finish_named(App *app, const char *requested_name) {
    char fallback[64];
    char clean[MAX_NAME_LENGTH + 1];
    char video_path[256];
    char thumbnail_path[256];
    app_default_name(app, fallback, sizeof(fallback));
    settings_sanitize_name(requested_name, fallback, clean, sizeof(clean));
    settings_build_path(clean, video_path, sizeof(video_path));
    settings_thumbnail_path(clean, thumbnail_path, sizeof(thumbnail_path));
    if (app_path_exists(video_path)) {
        app_message(app, tr(app, STR_ERROR), 2500);
        return 0;
    }
    if (rename(TEMP_RECORDING_FILE, video_path) != 0) {
        app_message(app, tr(app, STR_SAVE_ERROR), 2500);
        return 0;
    }
    if (app_path_exists(thumbnail_path)) remove(thumbnail_path);
    rename(TEMP_THUMBNAIL_FILE, thumbnail_path);
    settings_set_number((unsigned int)app->name_number);
    settings_save();
    app->state = APP_MENU;
    app_rebuild(app);
    return 1;
}

static void app_cancel_name(App *app) {
    app_remove_temp(app);
    app->state = APP_MENU;
    app_rebuild(app);
}

static void app_check_storage(App *app) {
    struct stat info;
    settings_defaults();
    settings_ensure_dirs();
    app->save_found = settings_load();
    app->storage_ok = stat(RECORDINGS_DIR, &info) == 0 && S_ISDIR(info.st_mode);
    app->language = i18n_language((Lang)g_settings.lang);
    app->theme = ui_theme(g_settings.theme);
}

static void app_scan_gallery(App *app) {
    DIR *directory;
    struct dirent *entry;
    app->gallery_count = 0;
    app->gallery_selection = 0;
    app->gallery_top = 0;
    if (!app->storage_ok) return;
    directory = opendir(RECORDINGS_DIR);
    if (!directory) return;
    while ((entry = readdir(directory)) != NULL && app->gallery_count < MAX_FILES) {
        const char *name = entry->d_name;
        size_t length = strlen(name);
        if (length < 5 || strcasecmp(name + length - 4, ".avi") != 0) continue;
        if (strcmp(name, "_recording_tmp.avi") == 0) continue;
        snprintf(app->gallery_files[app->gallery_count], 256, "%s", name);
        app->gallery_count++;
    }
    closedir(directory);
    for (int i = 1; i < app->gallery_count; i++) {
        char current[256];
        int j = i - 1;
        snprintf(current, sizeof(current), "%s", app->gallery_files[i]);
        while (j >= 0 && strcasecmp(app->gallery_files[j], current) > 0) {
            snprintf(app->gallery_files[j + 1], 256, "%s", app->gallery_files[j]);
            j--;
        }
        snprintf(app->gallery_files[j + 1], 256, "%s", current);
    }
}

static void app_gallery_path(App *app, int index, char *out, size_t out_size) {
    snprintf(out, out_size, RECORDINGS_DIR "/%s", app->gallery_files[index]);
}

static void app_gallery_thumbnail(App *app, int index, char *out, size_t out_size) {
    char name[256];
    char *extension;
    snprintf(name, sizeof(name), "%s", app->gallery_files[index]);
    extension = strrchr(name, '.');
    if (extension) strcpy(extension, ".jpg");
    snprintf(out, out_size, RECORDINGS_DIR "/%s", name);
}

static void app_blit_thumbnail(App *app, UiCanvas *canvas, const char *path, int x, int y, int width, int height) {
    (void)app;
    FILE *file = fopen(path, "rb");
    long size;
    unsigned char *data = NULL;
    JpegImage image = {NULL, 0, 0};
    SDL_Surface *surface = NULL;
    if (file) {
        fseek(file, 0, SEEK_END);
        size = ftell(file);
        fseek(file, 0, SEEK_SET);
        if (size > 0 && size <= 1024 * 1024) data = malloc((size_t)size);
        if (data && fread(data, 1, (size_t)size, file) == (size_t)size &&
            jpeg_decode_frame(data, (size_t)size, &image)) {
            surface = SDL_CreateRGBSurfaceWithFormatFrom(image.pixels, image.width, image.height, 24,
                                                          image.width * 3, SDL_PIXELFORMAT_RGB24);
        }
        free(data);
        fclose(file);
    }
    if (surface) {
        SDL_Rect source = {0, 0, image.width, image.height};
        SDL_Rect destination = {x, y, width, height};
        SDL_BlitScaled(surface, &source, canvas->surface, &destination);
        SDL_FreeSurface(surface);
    } else {
        ui_canvas_glass(canvas, x, y, width, height);
    }
    if (image.pixels) jpeg_image_free(&image);
}

static void app_draw_menu(App *app, UiCanvas *canvas) {
    static const StrId labels[] = {STR_RECORD, STR_RECORDINGS, STR_SETTINGS, STR_EXIT};
    for (int i = 0; i < 4; i++) {
        SDL_Color color = i == 0 ? app->theme->danger : (i == 3 ? app->theme->dim : app->theme->accent);
        ui_canvas_button(canvas, 80, 100 + i * 78, 480, 58, tr(app, labels[i]), color, app->menu_selection == i);
    }
    if (!app->storage_ok) {
        ui_canvas_text(canvas, 80, 430, tr(app, STR_NO_STORAGE), app->theme->danger);
    } else {
        ui_canvas_text(canvas, 80, 430, tr(app, STR_READY), app->theme->success);
        if (!app->save_found) ui_canvas_text(canvas, 350, 430, tr(app, STR_NO_SAVE), app->theme->dim);
    }
}

static void app_draw_record_base(App *app, UiCanvas *canvas) {
    ui_canvas_text_centered(canvas, 0, 18, 640, tr(app, STR_TITLE), app->theme->text);
    if (app->camera_failed) {
        ui_canvas_text_centered(canvas, 0, 62, 640, tr(app, STR_NO_CAMERA), app->theme->danger);
    } else if (app->state == APP_RECORD_COUNTDOWN) {
        ui_canvas_text_centered(canvas, 0, 62, 640, tr(app, STR_COUNTDOWN), app->theme->warning);
    } else if (app->state == APP_RECORDING) {
        ui_canvas_text_centered(canvas, 0, 62, 640, tr(app, STR_RECORDING), app->theme->danger);
    } else {
        ui_canvas_text_centered(canvas, 0, 62, 640, tr(app, STR_READY), app->theme->success);
    }
    if (app->state == APP_RECORDING || app->state == APP_RECORD_COUNTDOWN) {
        ui_canvas_button(canvas, 170, 420, 300, 44, tr(app, STR_PRESS_STOP), app->theme->danger, 1);
    } else {
        ui_canvas_button(canvas, 40, 420, 260, 44, tr(app, STR_PRESS_RECORD), app->theme->danger, 1);
        ui_canvas_button(canvas, 340, 420, 260, 44, tr(app, STR_BACK), app->theme->accent, 0);
    }
}

static KeyboardLayout app_keyboard_layout(const App *app) {
    (void)app;
    return g_settings.lang == LANG_FR ? KB_AZERTY : KB_QWERTY;
}

static void app_key_label(App *app, int row, int col, char *label, size_t label_size) {
    int character = keyboard_char(app_keyboard_layout(app), row, col, app->name_shift != 0);
    KbSpecial special = keyboard_special(row, col);
    label[0] = 0;
    if (character >= 0) {
        label[0] = (char)character;
        label[1] = 0;
    } else if (special == KB_SHIFT) {
        snprintf(label, label_size, "%s", tr(app, STR_SHIFT));
    } else if (special == KB_BACKSPACE) {
        snprintf(label, label_size, "%s", tr(app, STR_BACKSPACE));
    } else if (special == KB_SPACE) {
        snprintf(label, label_size, "%s", tr(app, STR_SPACE));
    } else if (special == KB_OK) {
        snprintf(label, label_size, "%s", tr(app, STR_OK));
    } else if (special == KB_CANCEL) {
        snprintf(label, label_size, "%s", tr(app, STR_CANCEL));
    }
}

static void app_draw_name(App *app, UiCanvas *canvas) {
    char input[MAX_NAME_LENGTH + 3];
    ui_canvas_text_centered(canvas, 0, 18, 640, tr(app, STR_NAME_PROMPT), app->theme->text);
    snprintf(input, sizeof(input), "%s_", app->name_input);
    ui_canvas_text_centered(canvas, 0, 62, 640, input, app->theme->warning);
    for (int row = 0; row < 6; row++) {
        for (int col = 0; col < 10; col++) {
            char label[32];
            int x = 50 + col * 54;
            int y = 110 + row * 44;
            int selected = app->name_row == row && app->name_col == col;
            app_key_label(app, row, col, label, sizeof(label));
            if (label[0]) ui_canvas_button(canvas, x, y, 48, 36, label,
                                           selected ? app->theme->warning : app->theme->accent, selected);
            else if (selected) ui_canvas_glass(canvas, x, y, 48, 36);
        }
    }
}

static const char *app_quality_name(App *app) {
    if (g_settings.quality == QUALITY_LOW) return tr(app, STR_QUALITY_LOW);
    if (g_settings.quality == QUALITY_HIGH) return tr(app, STR_QUALITY_HIGH);
    return tr(app, STR_QUALITY_MEDIUM);
}

static void app_draw_settings(App *app, UiCanvas *canvas) {
    static const StrId labels[] = {STR_QUALITY, STR_LANGUAGE, STR_NAMING, STR_THEME};
    const char *values[] = {
        app_quality_name(app),
        app->language->native_name,
        g_settings.naming == NAME_AUTO ? tr(app, STR_NAME_AUTO) : tr(app, STR_NAME_ASK),
        ""
    };
    for (int i = 0; i < 4; i++) {
        int y = 82 + i * 82;
        ui_canvas_glass(canvas, 60, y, 520, 62);
        ui_canvas_text(canvas, 78, y + 8, tr(app, labels[i]), app->theme->dim);
        if (i < 3) ui_canvas_text(canvas, 78, y + 32, values[i], app->theme->text);
        if (app->settings_selection == i) {
            ui_canvas_text(canvas, 510, y + 8, ">", app->theme->warning);
        }
    }
    for (int i = 0; i < THEME_COUNT; i++) {
        const UiTheme *swatch = ui_theme(i);
        int x = 82 + i * 66;
        ui_canvas_swatch(canvas, x, 342, 48, 48, swatch);
        if (i == g_settings.theme) ui_canvas_text(canvas, x + 16, 350, "*", swatch->text);
    }
    ui_canvas_button(canvas, 170, 420, 300, 44, tr(app, STR_BACK), app->theme->accent, 1);
}

static void app_draw_gallery(App *app, UiCanvas *canvas) {
    ui_canvas_text_centered(canvas, 0, 18, 640, tr(app, STR_RECORDINGS), app->theme->text);
    if (app->gallery_count == 0) {
        ui_canvas_text_centered(canvas, 0, 190, 640, tr(app, STR_EMPTY), app->theme->dim);
    } else {
        for (int row = 0; row < GALLERY_PAGE && app->gallery_top + row < app->gallery_count; row++) {
            int index = app->gallery_top + row;
            int y = 76 + row * 54;
            char thumbnail[256];
            char name[256];
            app_gallery_thumbnail(app, index, thumbnail, sizeof(thumbnail));
            snprintf(name, sizeof(name), "%s", app->gallery_files[index]);
            if (index == app->gallery_selection) ui_canvas_glass(canvas, 40, y - 4, 560, 50);
            app_blit_thumbnail(app, canvas, thumbnail, 48, y, 72, 44);
            ui_canvas_text(canvas, 136, y + 8, name, index == app->gallery_selection ? app->theme->warning : app->theme->text);
        }
    }
    ui_canvas_button(canvas, 170, 420, 300, 44, tr(app, STR_BACK), app->theme->accent, 1);
}

static void app_draw_player_base(App *app, UiCanvas *canvas) {
    ui_canvas_text_centered(canvas, 0, 14, 640, app->current_file, app->theme->text);
    ui_canvas_button(canvas, 170, 430, 300, 38, tr(app, STR_STOP), app->theme->danger, 1);
}

static void app_rebuild(App *app) {
    UiCanvas canvas;
    if (app->overlay_texture) {
        SDL_DestroyTexture(app->overlay_texture);
        app->overlay_texture = NULL;
    }
    app->overlay_text[0] = 0;
    if (app->screen_texture) {
        SDL_DestroyTexture(app->screen_texture);
        app->screen_texture = NULL;
    }
    if (!ui_canvas_begin(&canvas, &app->ui, app->theme)) return;
    switch (app->state) {
        case APP_MENU: app_draw_menu(app, &canvas); break;
        case APP_RECORD_PREVIEW:
        case APP_RECORD_COUNTDOWN:
        case APP_RECORDING: app_draw_record_base(app, &canvas); break;
        case APP_NAME: app_draw_name(app, &canvas); break;
        case APP_GALLERY: app_draw_gallery(app, &canvas); break;
        case APP_PLAYER: app_draw_player_base(app, &canvas); break;
        case APP_SETTINGS: app_draw_settings(app, &canvas); break;
        case APP_QUIT: break;
    }
    app->screen_texture = ui_canvas_end(&canvas);
}

static void app_enter_record(App *app) {
    app->state = APP_RECORD_PREVIEW;
    app->camera_failed = 0;
    if (!camera_open(&app->camera, g_settings.quality)) {
        app->camera_failed = 1;
        app_message(app, tr(app, STR_NO_CAMERA), 3000);
    } else {
        app->camera_is_open = 1;
    }
    app_rebuild(app);
}

static void app_leave_record(App *app) {
    if (app->camera_is_open) {
        camera_close(&app->camera);
        app->camera_is_open = 0;
    }
    if (app->camera_texture) {
        SDL_DestroyTexture(app->camera_texture);
        app->camera_texture = NULL;
    }
    app->state = APP_MENU;
    app_rebuild(app);
}

static void app_start_countdown(App *app) {
    if (!app->camera_is_open || app->camera_failed) {
        app_message(app, tr(app, STR_NO_CAMERA), 2500);
        return;
    }
    if (!app->storage_ok) {
        app_message(app, tr(app, STR_NO_STORAGE), 2500);
        return;
    }
    app_remove_temp(app);
    app->countdown_started = SDL_GetTicks();
    app->countdown_value = 3;
    app->state = APP_RECORD_COUNTDOWN;
    app_rebuild(app);
}

static void app_begin_recording(App *app) {
    int width;
    int height;
    int fps;
    settings_quality_info(g_settings.quality, &width, &height, &fps);
    if (!avi_writer_start(&app->writer, TEMP_RECORDING_FILE, (unsigned int)width, (unsigned int)height, (unsigned int)fps)) {
        app_message(app, tr(app, STR_SAVE_ERROR), 3000);
        app->state = APP_RECORD_PREVIEW;
        app_rebuild(app);
        return;
    }
    app->writer_active = 1;
    app->recording_started = SDL_GetTicks();
    app->state = APP_RECORDING;
    app_rebuild(app);
}

static void app_stop_recording(App *app) {
    int frames;
    int ok;
    if (!app->writer_active) return;
    frames = (int)app->writer.frames;
    ok = avi_writer_finish(&app->writer);
    app->writer_active = 0;
    if (!ok || frames == 0) {
        app_remove_temp(app);
        app->state = APP_RECORD_PREVIEW;
        app_message(app, tr(app, STR_FRAME_ERROR), 3000);
        app_rebuild(app);
        return;
    }
    if (g_settings.naming == NAME_AUTO) {
        char name[64];
        app_default_name(app, name, sizeof(name));
        app_finish_named(app, name);
    } else {
        app_default_name(app, app->name_input, sizeof(app->name_input));
        app->name_length = (int)strlen(app->name_input);
        app->name_row = 0;
        app->name_col = 0;
        app->name_shift = 0;
        app->state = APP_NAME;
        app_rebuild(app);
    }
}

static void app_capture_frame(App *app) {
    size_t frame_size = 0;
    int result = camera_read_frame(&app->camera, &frame_size);
    if (result < 0) return;
    if (result == 0) return;
    if (frame_size > app->camera.frame_capacity) return;
    {
        JpegImage image;
        if (jpeg_decode_frame(app->camera.frame, frame_size, &image)) {
            if (app->camera_texture) SDL_DestroyTexture(app->camera_texture);
            app->camera_texture = ui_texture_from_rgb(&app->ui, image.pixels, image.width, image.height);
            app->camera_texture_width = image.width;
            app->camera_texture_height = image.height;
            jpeg_image_free(&image);
        }
    }
    if (app->state == APP_RECORDING && app->writer_active) {
        int first = app->writer.frames == 0;
        if (first && !app_write_file(TEMP_THUMBNAIL_FILE, app->camera.frame, frame_size)) {
            app_message(app, tr(app, STR_SAVE_ERROR), 3000);
            app_stop_recording(app);
            return;
        }
        if (!avi_writer_write_frame(&app->writer, app->camera.frame, frame_size)) {
            app_message(app, tr(app, STR_STORAGE_FULL), 3000);
            app_stop_recording(app);
        }
    }
}

static void app_update_record(App *app) {
    if (!app->camera_is_open) return;
    if (app->state == APP_RECORD_COUNTDOWN) {
        unsigned int elapsed = SDL_GetTicks() - app->countdown_started;
        app->countdown_value = 3 - (int)(elapsed / 1000);
        if (elapsed >= 3000) app_begin_recording(app);
    }
    if (app->state == APP_RECORD_PREVIEW || app->state == APP_RECORD_COUNTDOWN || app->state == APP_RECORDING) {
        app_capture_frame(app);
    }
}

static void app_stop_player(App *app) {
    if (app->player_active) avi_reader_close(&app->player);
    app->player_active = 0;
    if (app->player_texture) {
        SDL_DestroyTexture(app->player_texture);
        app->player_texture = NULL;
    }
    app->state = APP_GALLERY;
    app_rebuild(app);
}

static void app_play_selected(App *app) {
    char path[256];
    if (app->gallery_count == 0) return;
    app_gallery_path(app, app->gallery_selection, path, sizeof(path));
    if (!avi_reader_open(&app->player, path)) {
        app_message(app, tr(app, STR_FRAME_ERROR), 2500);
        return;
    }
    app->player_active = 1;
    app->player_width = (int)app->player.width;
    app->player_height = (int)app->player.height;
    app->player_fps = (int)app->player.fps;
    app->player_frame = 0;
    app->player_next_frame = 0;
    snprintf(app->current_file, sizeof(app->current_file), "%s", app->gallery_files[app->gallery_selection]);
    app->state = APP_PLAYER;
    app_rebuild(app);
}

static void app_update_player(App *app) {
    size_t frame_size = 0;
    int result;
    if (!app->player_active || SDL_GetTicks() < app->player_next_frame) return;
    result = avi_reader_next_frame(&app->player, app->media_buffer, MEDIA_CAPACITY, &frame_size);
    if (result == 0) {
        app_stop_player(app);
        return;
    }
    if (result < 0) {
        app_message(app, tr(app, STR_FRAME_ERROR), 2500);
        app_stop_player(app);
        return;
    }
    {
        JpegImage image;
        if (jpeg_decode_frame(app->media_buffer, frame_size, &image)) {
            if (app->player_texture) SDL_DestroyTexture(app->player_texture);
            app->player_texture = ui_texture_from_rgb(&app->ui, image.pixels, image.width, image.height);
            jpeg_image_free(&image);
        }
    }
    app->player_frame++;
    app->player_next_frame = SDL_GetTicks() + (app->player_fps > 0 ? 1000 / app->player_fps : 66);
}

static void app_settings_change(App *app, int direction) {
    switch (app->settings_selection) {
        case 0:
            g_settings.quality = (Quality)((g_settings.quality + direction + QUALITY_COUNT) % QUALITY_COUNT);
            break;
        case 1:
            g_settings.lang = (g_settings.lang + direction + LANG_COUNT) % LANG_COUNT;
            app->language = i18n_language((Lang)g_settings.lang);
            break;
        case 2:
            g_settings.naming = (NamingMode)((g_settings.naming + direction + NAMING_COUNT) % NAMING_COUNT);
            break;
        case 3:
            g_settings.theme = (g_settings.theme + direction + THEME_COUNT) % THEME_COUNT;
            app->theme = ui_theme(g_settings.theme);
            break;
    }
    if (!settings_save()) app_message(app, tr(app, STR_SAVE_ERROR), 2500);
    app_rebuild(app);
}

static void app_name_append(App *app, char c) {
    if (app->name_length >= MAX_NAME_LENGTH) return;
    app->name_input[app->name_length++] = c;
    app->name_input[app->name_length] = 0;
}

static void app_name_activate(App *app) {
    if (app->name_row < 4) {
        int character = keyboard_char(app_keyboard_layout(app), app->name_row, app->name_col, app->name_shift != 0);
        if (character >= 0) {
            app_name_append(app, (char)character);
            app->name_shift = 0;
            app_rebuild(app);
        }
        return;
    }
    switch (keyboard_special(app->name_row, app->name_col)) {
        case KB_SHIFT: app->name_shift = !app->name_shift; break;
        case KB_BACKSPACE:
            if (app->name_length > 0) app->name_input[--app->name_length] = 0;
            break;
        case KB_SPACE: app_name_append(app, ' '); break;
        case KB_OK: app_finish_named(app, app->name_input); break;
        case KB_CANCEL: app_cancel_name(app); break;
        default: break;
    }
    app_rebuild(app);
}

static int app_wrap(int value, int count) {
    if (count <= 0) return 0;
    value %= count;
    if (value < 0) value += count;
    return value;
}

static void app_handle_input(App *app, unsigned int pressed) {
    if (app->state == APP_NAME) {
        if (pressed & PAD_TRIANGLE) {
            app_cancel_name(app);
            return;
        }
        if (pressed & PAD_UP) app->name_row = (app->name_row + 5) % 6;
        if (pressed & PAD_DOWN) app->name_row = (app->name_row + 1) % 6;
        if (pressed & PAD_LEFT) app->name_col = (app->name_col + 9) % 10;
        if (pressed & PAD_RIGHT) app->name_col = (app->name_col + 1) % 10;
        if (pressed & PAD_CROSS) app_name_activate(app);
        else if (pressed) app_rebuild(app);
        return;
    }
    if (app->state == APP_PLAYER) {
        if (pressed & (PAD_TRIANGLE | PAD_CROSS | PAD_CIRCLE)) app_stop_player(app);
        return;
    }
    if (app->state == APP_RECORDING) {
        if (pressed & PAD_TRIANGLE) app_stop_recording(app);
        return;
    }
    if (app->state == APP_RECORD_COUNTDOWN) {
        if (pressed & (PAD_TRIANGLE | PAD_CIRCLE)) app->state = APP_RECORD_PREVIEW;
        if (pressed & (PAD_TRIANGLE | PAD_CIRCLE)) app_rebuild(app);
        return;
    }
    if (app->state == APP_RECORD_PREVIEW) {
        if (pressed & PAD_CROSS) app_start_countdown(app);
        else if (pressed & (PAD_TRIANGLE | PAD_CIRCLE)) app_leave_record(app);
        return;
    }
    if (app->state == APP_MENU) {
        if (pressed & PAD_UP) app->menu_selection = (app->menu_selection + 3) % 4;
        if (pressed & PAD_DOWN) app->menu_selection = (app->menu_selection + 1) % 4;
        if (pressed & PAD_CROSS) {
            if (app->menu_selection == 0) app_enter_record(app);
            else if (app->menu_selection == 1) {
                app_scan_gallery(app);
                app->state = APP_GALLERY;
                app_rebuild(app);
            } else if (app->menu_selection == 2) {
                app->settings_selection = 0;
                app->state = APP_SETTINGS;
                app_rebuild(app);
            } else {
                app->quit = 1;
            }
        }
        else if (pressed) app_rebuild(app);
        return;
    }
    if (app->state == APP_GALLERY) {
        if ((pressed & PAD_CIRCLE) || (pressed & PAD_TRIANGLE)) {
            app->state = APP_MENU;
            app_rebuild(app);
            return;
        }
        if (app->gallery_count > 0) {
            if (pressed & PAD_UP) app->gallery_selection = (app->gallery_selection + app->gallery_count - 1) % app->gallery_count;
            if (pressed & PAD_DOWN) app->gallery_selection = (app->gallery_selection + 1) % app->gallery_count;
            if (pressed & PAD_LEFT) app->gallery_selection = app_wrap(app->gallery_selection - GALLERY_PAGE, app->gallery_count);
            if (pressed & PAD_RIGHT) app->gallery_selection = app_wrap(app->gallery_selection + GALLERY_PAGE, app->gallery_count);
            app->gallery_top = (app->gallery_selection / GALLERY_PAGE) * GALLERY_PAGE;
            if (pressed & PAD_CROSS) app_play_selected(app);
            else if (pressed) app_rebuild(app);
        } else if (pressed) app_rebuild(app);
        return;
    }
    if (app->state == APP_SETTINGS) {
        if (pressed & (PAD_CIRCLE | PAD_TRIANGLE)) {
            app->state = APP_MENU;
            app_rebuild(app);
            return;
        }
        if (pressed & PAD_UP) app->settings_selection = (app->settings_selection + 3) % 4;
        if (pressed & PAD_DOWN) app->settings_selection = (app->settings_selection + 1) % 4;
        if (pressed & PAD_LEFT) app_settings_change(app, -1);
        else if (pressed & PAD_RIGHT) app_settings_change(app, 1);
        else if (pressed & PAD_CROSS) app_settings_change(app, 1);
        else if (pressed) app_rebuild(app);
    }
}

static SDL_Rect app_video_destination(int width, int height, int max_width, int max_height, int y) {
    SDL_Rect destination;
    int fitted_width = max_width;
    int fitted_height = fitted_width * height / width;
    if (fitted_height > max_height) {
        fitted_height = max_height;
        fitted_width = fitted_height * width / height;
    }
    destination.x = (640 - fitted_width) / 2;
    destination.y = y + (max_height - fitted_height) / 2;
    destination.w = fitted_width;
    destination.h = fitted_height;
    return destination;
}

static void app_format_time(char *out, size_t out_size, unsigned int seconds) {
    snprintf(out, out_size, "%02u:%02u", seconds / 60, seconds % 60);
}

static void app_update_overlay(App *app) {
    char text[64];
    int large = 0;
    text[0] = 0;
    if (app->state == APP_RECORD_COUNTDOWN) {
        snprintf(text, sizeof(text), "%d", app->countdown_value > 0 ? app->countdown_value : 1);
        large = 1;
    } else if (app->state == APP_RECORDING) {
        app_format_time(text, sizeof(text), (SDL_GetTicks() - app->recording_started) / 1000);
    } else if (app->state == APP_PLAYER && app->player_fps > 0) {
        app_format_time(text, sizeof(text), (unsigned int)app->player_frame / (unsigned int)app->player_fps);
    }
    if (strcmp(text, app->overlay_text) == 0) return;
    if (app->overlay_texture) {
        SDL_DestroyTexture(app->overlay_texture);
        app->overlay_texture = NULL;
    }
    snprintf(app->overlay_text, sizeof(app->overlay_text), "%s", text);
    if (text[0]) {
        if (large) {
            SDL_Surface *surface = TTF_RenderUTF8_Blended(app->ui.font_large, text, app->theme->warning);
            if (surface) {
                app->overlay_texture = SDL_CreateTextureFromSurface(app->ui.renderer, surface);
                SDL_FreeSurface(surface);
            }
        } else {
            app->overlay_texture = ui_text_texture(&app->ui, text, app->theme->text);
        }
    }
}

static void app_render(App *app) {
    SDL_SetRenderDrawColor(app->ui.renderer, app->theme->background.r, app->theme->background.g,
                           app->theme->background.b, 255);
    SDL_RenderClear(app->ui.renderer);
    if (app->screen_texture) ui_render_texture(&app->ui, app->screen_texture, NULL);
    if ((app->state == APP_RECORD_PREVIEW || app->state == APP_RECORD_COUNTDOWN || app->state == APP_RECORDING) &&
        app->camera_texture && app->camera_texture_width > 0 && app->camera_texture_height > 0) {
        SDL_Rect destination = app_video_destination(app->camera_texture_width, app->camera_texture_height, 600, 330, 82);
        ui_render_texture(&app->ui, app->camera_texture, &destination);
    }
    if (app->state == APP_PLAYER && app->player_texture) {
        SDL_Rect destination = app_video_destination(app->player_width, app->player_height, 640, 370, 48);
        ui_render_texture(&app->ui, app->player_texture, &destination);
    }
    app_update_overlay(app);
    if (app->overlay_texture) {
        int width = 0;
        int height = 0;
        SDL_Rect destination;
        SDL_QueryTexture(app->overlay_texture, NULL, NULL, &width, &height);
        destination.w = width;
        destination.h = height;
        if (app->state == APP_RECORD_COUNTDOWN) {
            destination.x = (640 - width) / 2;
            destination.y = 190;
        } else {
            destination.x = 500;
            destination.y = 18;
        }
        destination.y = app->state == APP_RECORD_COUNTDOWN ? destination.y : 18;
        ui_render_texture(&app->ui, app->overlay_texture, &destination);
    }
    if (app->message_until > SDL_GetTicks()) {
        ui_render_text(&app->ui, 20, 450, app->message, app->theme->danger);
    }
    ui_present(&app->ui);
}

static void app_cleanup(App *app) {
    if (app->writer_active) avi_writer_abort(&app->writer);
    if (app->player_active) avi_reader_close(&app->player);
    if (app->camera_is_open) camera_close(&app->camera);
    if (app->camera_texture) SDL_DestroyTexture(app->camera_texture);
    if (app->player_texture) SDL_DestroyTexture(app->player_texture);
    if (app->screen_texture) SDL_DestroyTexture(app->screen_texture);
    if (app->overlay_texture) SDL_DestroyTexture(app->overlay_texture);
    free(app->media_buffer);
    ui_shutdown(&app->ui);
}

int app_run(const unsigned char *font_data, size_t font_size) {
    App app;
    memset(&app, 0, sizeof(app));
    app.state = APP_MENU;
    app.menu_selection = 0;
    app.media_buffer = memalign(64, MEDIA_CAPACITY);
    if (!app.media_buffer || !ui_init(&app.ui, font_data, font_size)) {
        free(app.media_buffer);
        return 1;
    }
    app_check_storage(&app);
    app_rebuild(&app);
    while (!app.quit) {
        unsigned int pressed = 0;
        unsigned int held = 0;
        ps2_read_buttons(&pressed, &held);
        (void)held;
        app_handle_input(&app, pressed);
        if (app.state == APP_RECORD_PREVIEW || app.state == APP_RECORD_COUNTDOWN || app.state == APP_RECORDING) {
            app_update_record(&app);
        } else if (app.state == APP_PLAYER) {
            app_update_player(&app);
        }
        app_render(&app);
        SDL_Delay(10);
    }
    app_cleanup(&app);
    return 0;
}
