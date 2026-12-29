EE_BIN = eyetoycam.elf
EE_OBJS = src/main.o
EE_CFLAGS = -I$(PS2SDK)/include -G0 -Wall -Wextra
EE_LDFLAGS = -L$(PS2SDK)/lib
LIBS = -lkernel -ldebug

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
