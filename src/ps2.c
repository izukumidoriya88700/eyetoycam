#include <kernel.h>
#include <delaythread.h>
#include <sifrpc.h>
#include <loadfile.h>
#define NEWLIB_PORT_AWARE
#include <fileio.h>
#include <string.h>

#include "ps2.h"

extern unsigned int size_usbd_irx;
extern unsigned char usbd_irx[];
extern unsigned int size_usbhdfsd_irx;
extern unsigned char usbhdfsd_irx[];
extern unsigned int size_ps2cam_irx;
extern unsigned char ps2cam_irx[];
extern unsigned int size_padman_irx;
extern unsigned char padman_irx[];

static unsigned char pad_buffer[256] __attribute__((aligned(64)));
static unsigned int previous_buttons;

static int load_embedded_module(void *data, unsigned int size) {
    return SifExecModuleBuffer(data, size, 0, NULL, NULL);
}

static int load_module(void *data, unsigned int size, const char *rom_path) {
    int result = load_embedded_module(data, size);
    if (result >= 0) return result;
    return SifLoadModule(rom_path, 0, NULL);
}

static int wait_pad_ready(void) {
    int attempt;
    for (attempt = 0; attempt < 5000; attempt++) {
        int state = padGetState(0, 0);
        if (state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) return 1;
        if (state == PAD_STATE_DISCONN || state == PAD_STATE_ERROR) return 0;
        DelayThread(1000);
    }
    return 0;
}

int ps2_init(void) {
    previous_buttons = 0;
    sceSifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    (void)load_module(usbd_irx, size_usbd_irx, "rom0:USBD");
    (void)load_module(usbhdfsd_irx, size_usbhdfsd_irx, "rom0:USBHDFSD");
    (void)load_module(ps2cam_irx, size_ps2cam_irx, "rom0:PS2CAM");
    (void)load_module(padman_irx, size_padman_irx, "rom0:PADMAN");
    if (fioInit() < 0) return 0;
    if (!padInit(0)) return 0;
    if (!padPortOpen(0, 0, pad_buffer)) return 0;
    if (!wait_pad_ready()) return 0;
    return 1;
}

void ps2_shutdown(void) {
    padEnd();
    fioExit();
}

void ps2_read_buttons(unsigned int *pressed, unsigned int *held) {
    struct padButtonStatus status;
    unsigned int current;
    if (!padRead(0, 0, &status)) {
        *pressed = 0;
        *held = previous_buttons;
        return;
    }
    current = (unsigned int)(0xffffu ^ status.btns);
    *pressed = current & ~previous_buttons;
    *held = current;
    previous_buttons = current;
}
