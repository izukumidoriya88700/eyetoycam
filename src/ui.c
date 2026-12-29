#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ui.h"

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480
#define RGB15(r, g, b) { (unsigned char)(((r) << 3) | ((r) >> 2)), (unsigned char)(((g) << 3) | ((g) >> 2)), (unsigned char)(((b) << 3) | ((b) >> 2)), 255 }

static const UiTheme themes[THEME_COUNT] = {
    { RGB15(3, 3, 3), RGB15(6, 7, 8), RGB15(3, 3, 3), RGB15(29, 30, 31), RGB15(14, 16, 20), RGB15(12, 18, 31), RGB15(31, 5, 5), RGB15(10, 31, 18), RGB15(31, 31, 10) },
    { RGB15(26, 28, 31), RGB15(31, 31, 31), RGB15(27, 29, 31), RGB15(5, 6, 9), RGB15(15, 16, 19), RGB15(6, 10, 26), RGB15(30, 2, 2), RGB15(0, 24, 10), RGB15(26, 22, 0) },
    { RGB15(4, 16, 9), RGB15(12, 25, 15), RGB15(5, 17, 10), RGB15(26, 31, 28), RGB15(16, 24, 19), RGB15(12, 18, 31), RGB15(31, 8, 8), RGB15(16, 31, 22), RGB15(31, 31, 10) },
    { RGB15(20, 4, 5), RGB15(28, 12, 13), RGB15(20, 5, 6), RGB15(31, 26, 26), RGB15(26, 16, 17), RGB15(12, 18, 31), RGB15(31, 8, 8), RGB15(10, 31, 18), RGB15(31, 31, 10) },
    { RGB15(14, 8, 20), RGB15(23, 16, 28), RGB15(15, 9, 21), RGB15(29, 26, 31), RGB15(22, 17, 26), RGB15(29, 16, 31), RGB15(31, 5, 5), RGB15(10, 31, 18), RGB15(31, 31, 10) },
    { RGB15(20, 8, 14), RGB15(28, 16, 22), RGB15(20, 9, 15), RGB15(31, 27, 30), RGB15(26, 18, 22), RGB15(31, 18, 26), RGB15(31, 5, 5), RGB15(10, 31, 18), RGB15(31, 31, 10) },
    { RGB15(6, 10, 20), RGB15(14, 19, 28), RGB15(7, 11, 21), RGB15(26, 29, 31), RGB15(17, 21, 27), RGB15(14, 20, 31), RGB15(31, 5, 5), RGB15(10, 31, 18), RGB15(31, 31, 10) }
};

static SDL_Color mix_color(SDL_Color a, SDL_Color b, int value, int total) {
    SDL_Color result;
    if (total <= 1) value = 0;
    result.r = (unsigned char)(a.r + (((int)b.r - a.r) * value) / total);
    result.g = (unsigned char)(a.g + (((int)b.g - a.g) * value) / total);
    result.b = (unsigned char)(a.b + (((int)b.b - a.b) * value) / total);
    result.a = 255;
    return result;
}

static void fill_rect(SDL_Surface *surface, SDL_Rect *rect, SDL_Color color) {
    Uint32 mapped = SDL_MapRGB(surface->format, color.r, color.g, color.b);
    SDL_FillRect(surface, rect, mapped);
}

static int small_sqrt(int value) {
    int result = 0;
    while ((result + 1) * (result + 1) <= value) result++;
    return result;
}

int ui_init(Ui *ui, const unsigned char *font_data, size_t font_size) {
    SDL_RWops *font_rw;
    memset(ui, 0, sizeof(*ui));
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 0;
    if (TTF_Init() != 0) {
        SDL_Quit();
        return 0;
    }
    ui->window = SDL_CreateWindow("eyetoycam", 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_SHOWN);
    if (!ui->window) {
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    ui->renderer = SDL_CreateRenderer(ui->window, -1, SDL_RENDERER_ACCELERATED);
    if (!ui->renderer) ui->renderer = SDL_CreateRenderer(ui->window, -1, SDL_RENDERER_SOFTWARE);
    if (!ui->renderer) {
        SDL_DestroyWindow(ui->window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    font_rw = SDL_RWFromConstMem(font_data, (int)font_size);
    if (!font_rw) {
        SDL_DestroyRenderer(ui->renderer);
        SDL_DestroyWindow(ui->window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    ui->font = TTF_OpenFontRW(font_rw, 1, 22);
    if (!ui->font) {
        SDL_DestroyRenderer(ui->renderer);
        SDL_DestroyWindow(ui->window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    font_rw = SDL_RWFromConstMem(font_data, (int)font_size);
    if (!font_rw) {
        TTF_CloseFont(ui->font);
        SDL_DestroyRenderer(ui->renderer);
        SDL_DestroyWindow(ui->window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    ui->font_large = TTF_OpenFontRW(font_rw, 1, 64);
    if (!ui->font_large) {
        TTF_CloseFont(ui->font);
        SDL_DestroyRenderer(ui->renderer);
        SDL_DestroyWindow(ui->window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    SDL_SetRenderDrawBlendMode(ui->renderer, SDL_BLENDMODE_BLEND);
    return 1;
}

void ui_shutdown(Ui *ui) {
    if (ui->font_large) TTF_CloseFont(ui->font_large);
    if (ui->font) TTF_CloseFont(ui->font);
    if (ui->renderer) SDL_DestroyRenderer(ui->renderer);
    if (ui->window) SDL_DestroyWindow(ui->window);
    TTF_Quit();
    SDL_Quit();
    memset(ui, 0, sizeof(*ui));
}

const UiTheme *ui_theme(int theme) {
    if (theme < 0 || theme >= THEME_COUNT) theme = 0;
    return &themes[theme];
}

int ui_canvas_begin(UiCanvas *canvas, Ui *ui, const UiTheme *theme) {
    canvas->ui = ui;
    canvas->theme = theme;
    canvas->surface = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_WIDTH, SCREEN_HEIGHT, 32, SDL_PIXELFORMAT_RGBA32);
    if (!canvas->surface) return 0;
    ui_canvas_clear(canvas);
    return 1;
}

SDL_Texture *ui_canvas_end(UiCanvas *canvas) {
    SDL_Texture *texture;
    if (!canvas->surface) return NULL;
    texture = SDL_CreateTextureFromSurface(canvas->ui->renderer, canvas->surface);
    SDL_FreeSurface(canvas->surface);
    canvas->surface = NULL;
    return texture;
}

void ui_canvas_clear(UiCanvas *canvas) {
    if (canvas->surface) fill_rect(canvas->surface, NULL, canvas->theme->background);
}

void ui_canvas_glass(UiCanvas *canvas, int x, int y, int width, int height) {
    int row;
    int radius = 8;
    if (!canvas->surface || width < 2 || height < 2) return;
    if (radius > height / 2) radius = height / 2;
    if (radius > width / 2) radius = width / 2;
    for (row = 0; row < height; row++) {
        int distance = row < height - 1 - row ? row : height - 1 - row;
        int inset = 0;
        SDL_Rect rect;
        SDL_Color color;
        if (distance < radius) {
            int delta = radius - distance;
            inset = radius - small_sqrt(radius * radius - delta * delta);
        }
        color = mix_color(canvas->theme->glass_top, canvas->theme->glass_bottom, row, height - 1);
        rect.x = x + inset;
        rect.y = y + row;
        rect.w = width - inset * 2;
        rect.h = 1;
        fill_rect(canvas->surface, &rect, color);
    }
}

void ui_canvas_swatch(UiCanvas *canvas, int x, int y, int width, int height, const UiTheme *theme) {
    const UiTheme *saved = canvas->theme;
    canvas->theme = theme;
    ui_canvas_glass(canvas, x, y, width, height);
    canvas->theme = saved;
}

void ui_canvas_text(UiCanvas *canvas, int x, int y, const char *text, SDL_Color color) {
    SDL_Surface *text_surface;
    SDL_Rect destination;
    if (!canvas->surface || !text || !text[0]) return;
    text_surface = TTF_RenderUTF8_Blended(canvas->ui->font, text, color);
    if (!text_surface) return;
    destination.x = x;
    destination.y = y;
    destination.w = text_surface->w;
    destination.h = text_surface->h;
    SDL_BlitSurface(text_surface, NULL, canvas->surface, &destination);
    SDL_FreeSurface(text_surface);
}

void ui_canvas_text_centered(UiCanvas *canvas, int x, int y, int width, const char *text, SDL_Color color) {
    int text_width = 0;
    int text_height = 0;
    if (!text || !text[0]) return;
    TTF_SizeUTF8(canvas->ui->font, text, &text_width, &text_height);
    ui_canvas_text(canvas, x + (width - text_width) / 2, y, text, color);
}

void ui_canvas_button(UiCanvas *canvas, int x, int y, int width, int height, const char *label, SDL_Color color, int selected) {
    ui_canvas_glass(canvas, x, y, width, height);
    if (selected) {
        SDL_Rect border;
        border.x = x;
        border.y = y;
        border.w = width;
        border.h = 2;
        fill_rect(canvas->surface, &border, color);
        border.y = y + height - 2;
        fill_rect(canvas->surface, &border, color);
        border.y = y;
        border.h = height;
        border.w = 2;
        fill_rect(canvas->surface, &border, color);
        border.x = x + width - 2;
        fill_rect(canvas->surface, &border, color);
    }
    ui_canvas_text_centered(canvas, x, y + (height - 26) / 2, width, label ? label : "", color);
}

SDL_Texture *ui_texture_from_rgb(Ui *ui, const unsigned char *pixels, int width, int height) {
    SDL_Surface *surface;
    SDL_Texture *texture;
    if (!pixels || width <= 0 || height <= 0) return NULL;
    surface = SDL_CreateRGBSurfaceWithFormatFrom((void *)pixels, width, height, 24, width * 3, SDL_PIXELFORMAT_RGB24);
    if (!surface) return NULL;
    texture = SDL_CreateTextureFromSurface(ui->renderer, surface);
    SDL_FreeSurface(surface);
    return texture;
}

SDL_Texture *ui_text_texture(Ui *ui, const char *text, SDL_Color color) {
    SDL_Surface *surface;
    SDL_Texture *texture;
    if (!text || !text[0]) return NULL;
    surface = TTF_RenderUTF8_Blended(ui->font, text, color);
    if (!surface) return NULL;
    texture = SDL_CreateTextureFromSurface(ui->renderer, surface);
    SDL_FreeSurface(surface);
    return texture;
}

void ui_render_texture(Ui *ui, SDL_Texture *texture, const SDL_Rect *destination) {
    if (texture) SDL_RenderCopy(ui->renderer, texture, NULL, destination);
}

void ui_render_text(Ui *ui, int x, int y, const char *text, SDL_Color color) {
    SDL_Texture *texture = ui_text_texture(ui, text, color);
    SDL_Rect destination;
    int width = 0;
    int height = 0;
    if (!texture) return;
    SDL_QueryTexture(texture, NULL, NULL, &width, &height);
    destination.x = x;
    destination.y = y;
    destination.w = width;
    destination.h = height;
    ui_render_texture(ui, texture, &destination);
    SDL_DestroyTexture(texture);
}

void ui_render_text_large(Ui *ui, int x, int y, const char *text, SDL_Color color) {
    SDL_Surface *surface;
    SDL_Texture *texture;
    SDL_Rect destination;
    int width = 0;
    int height = 0;
    if (!text || !text[0]) return;
    surface = TTF_RenderUTF8_Blended(ui->font_large, text, color);
    if (!surface) return;
    texture = SDL_CreateTextureFromSurface(ui->renderer, surface);
    SDL_FreeSurface(surface);
    if (!texture) return;
    SDL_QueryTexture(texture, NULL, NULL, &width, &height);
    destination.x = x;
    destination.y = y;
    destination.w = width;
    destination.h = height;
    ui_render_texture(ui, texture, &destination);
    SDL_DestroyTexture(texture);
}

void ui_present(Ui *ui) {
    SDL_RenderPresent(ui->renderer);
}
