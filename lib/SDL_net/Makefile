SDK ?= /gg/ppc-warpos

CC     := ppc-warpos-gcc
AR     := ppc-warpos-ar
RANLIB := ppc-warpos-ranlib
M68K   := m68k-amigaos-gcc

CFLAGS = -O2 -Wall -mrelocatable
INCLUDES = -I. -I../../include -I$(SDK)/netinclude -I$(SDK)/include -I$(SDK)/os-includeppc

M68KFLAGS = -std=gnu99 -O2 -m68020 -noixemul -fno-leading-underscore -Wall -Wextra -DWARPUP -I.

OBJS = SDLnet.o SDLnetTCP.o SDLnetUDP.o SDLnetselect.o SDLnet_wos.o SDLnet_wos_68k.o

all: libSDL_net.a

libSDL_net.a: $(OBJS)
	rm -f $@
	$(AR) --target=elf32-powerpc rc $@ $(OBJS)
	$(RANLIB) $@

%_68k.o: %_68k.c SDLnet_wos.h
	$(M68K) $(M68KFLAGS) -c $< -o $@

%.o: %.c SDL_net.h SDLnetsys.h SDLnet_wos.h SDLnet_wos_ppc.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) libSDL_net.a

.PHONY: all clean
