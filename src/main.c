#include "app.h"
#include "ps2.h"

extern unsigned int size_eyetoycam_font;
extern unsigned char eyetoycam_font[];

int main(int argc, char *argv[]) {
    int result;
    (void)argc;
    (void)argv;
    if (!ps2_init()) return 1;
    result = app_run(eyetoycam_font, size_eyetoycam_font);
    ps2_shutdown();
    return result;
}
