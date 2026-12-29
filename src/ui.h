#ifndef UI_H
#define UI_H

#include <stddef.h>
#include <SDL.h>
#include <SDL_ttf.h>

#include "settings.h"

typedef struct {
    SDL_Color background;
    SDL_Color glass_top;
    SDL_Color glass_bottom;
    SDL_Color text;
    SDL_Color dim;
    SDL_Color accent;
    SDL_Color danger;
    SDL_Color success;
    SDL_Color warning;
} UiTheme;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    TTF_Font *font;
    TTF_Font *font_large;
} Ui;

typedef struct {
    Ui *ui;
    SDL_Surface *surface;
    const UiTheme *theme;
} UiCanvas;

int ui_init(Ui *ui, const unsigned char *font_data, size_t font_size);
void ui_shutdown(Ui *ui);
const UiTheme *ui_theme(int theme);

int ui_canvas_begin(UiCanvas *canvas, Ui *ui, const UiTheme *theme);
SDL_Texture *ui_canvas_end(UiCanvas *canvas);
void ui_canvas_clear(UiCanvas *canvas);
void ui_canvas_glass(UiCanvas *canvas, int x, int y, int width, int height);
void ui_canvas_swatch(UiCanvas *canvas, int x, int y, int width, int height, const UiTheme *theme);
void ui_canvas_text(UiCanvas *canvas, int x, int y, const char *text, SDL_Color color);
void ui_canvas_text_centered(UiCanvas *canvas, int x, int y, int width, const char *text, SDL_Color color);
void ui_canvas_button(UiCanvas *canvas, int x, int y, int width, int height, const char *label, SDL_Color color, int selected);

SDL_Texture *ui_texture_from_rgb(Ui *ui, const unsigned char *pixels, int width, int height);
SDL_Texture *ui_text_texture(Ui *ui, const char *text, SDL_Color color);
void ui_render_texture(Ui *ui, SDL_Texture *texture, const SDL_Rect *destination);
void ui_render_text(Ui *ui, int x, int y, const char *text, SDL_Color color);
void ui_render_text_large(Ui *ui, int x, int y, const char *text, SDL_Color color);
void ui_present(Ui *ui);

#endif
