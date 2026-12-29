EE_BIN = eyetoycam.elf
EE_OBJS = \
	src/main.o \
	src/app.o \
	src/settings.o \
	src/i18n.o \
	src/keyboard.o \
	src/avi.o \
	src/jpeg.o \
	src/ui.o \
	src/ps2.o \
	src/camera.o \
	build/usbd_irx.o \
	build/usbhdfsd_irx.o \
	build/ps2cam_irx.o \
	build/padman_irx.o \
	build/font_data.o
EE_CFLAGS = -G0 -Wall -Wextra -Isrc -I$(PS2SDK)/ports/include -I$(PS2SDK)/ports/include/SDL2 -I$(PS2SDK)/ports/include/freetype2 -I$(PS2DEV)/gsKit/include
EE_LDFLAGS = -L$(PS2SDK)/ports/lib -L$(PS2DEV)/gsKit/lib
EE_LIBS = -lSDL2 -lSDL2_ttf -ljpeg -lfreetype -lpng16 -lz -lps2_drivers -lgskit -ldmakit -lps2cam -lpad -lkernel -lc -lm

all: $(EE_BIN)

ifneq ($(MAKECMDGOALS),test)
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
endif

build/usbd_irx.c: $(PS2SDK)/iop/irx/usbd.irx
	mkdir -p build
	$(PS2SDK)/bin/bin2c $< $@ usbd_irx

build/usbhdfsd_irx.c: $(PS2SDK)/iop/irx/usbhdfsd.irx
	mkdir -p build
	$(PS2SDK)/bin/bin2c $< $@ usbhdfsd_irx

build/ps2cam_irx.c: $(PS2SDK)/iop/irx/ps2cam.irx
	mkdir -p build
	$(PS2SDK)/bin/bin2c $< $@ ps2cam_irx

build/padman_irx.c: $(PS2SDK)/iop/irx/padman.irx
	mkdir -p build
	$(PS2SDK)/bin/bin2c $< $@ padman_irx

build/font_data.c: assets/DejaVuSans.ttf
	mkdir -p build
	$(PS2SDK)/bin/bin2c $< $@ eyetoycam_font

clean:
	rm -rf build src/*.o $(EE_BIN)

test:
	$(MAKE) -f tests/host/Makefile test

.PHONY: all clean test
