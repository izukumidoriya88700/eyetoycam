#ifndef I18N_H
#define I18N_H

typedef enum {
    LANG_EN = 0,
    LANG_FR = 1,
    LANG_COUNT = 2
} Lang;

typedef enum {
    STR_TITLE,
    STR_RECORD,
    STR_RECORDINGS,
    STR_SETTINGS,
    STR_EXIT,
    STR_BACK,
    STR_READY,
    STR_NO_CAMERA,
    STR_NO_STORAGE,
    STR_RECORDING,
    STR_COUNTDOWN,
    STR_PRESS_RECORD,
    STR_PRESS_STOP,
    STR_STOP,
    STR_PLAY,
    STR_PLAYING,
    STR_EMPTY,
    STR_NAME_PROMPT,
    STR_OK,
    STR_CANCEL,
    STR_SPACE,
    STR_BACKSPACE,
    STR_SHIFT,
    STR_QUALITY,
    STR_LANGUAGE,
    STR_NAMING,
    STR_THEME,
    STR_SAVED,
    STR_SAVE_ERROR,
    STR_QUALITY_LOW,
    STR_QUALITY_MEDIUM,
    STR_QUALITY_HIGH,
    STR_NAME_AUTO,
    STR_NAME_ASK,
    STR_VIDEO,
    STR_NO_SAVE,
    STR_SAVE_FOUND,
    STR_ERROR,
    STR_FRAME_ERROR,
    STR_STORAGE_FULL,
    STR_COUNT
} StrId;

typedef struct {
    const char *native_name;
    const char *str[STR_COUNT];
} Language;

const Language *i18n_language(Lang lang);

#endif
