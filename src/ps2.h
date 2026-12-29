#ifndef PS2_H
#define PS2_H

#include <libpad.h>

int ps2_init(void);
void ps2_shutdown(void);
void ps2_read_buttons(unsigned int *pressed, unsigned int *held);

#endif
