SDK ?= /gg/ppc-warpos

CC     := ppc-warpos-gcc
AR     := ppc-warpos-ar
RANLIB := ppc-warpos-ranlib

CFLAGS = -O2 -Wall -mrelocatable
INCLUDES = -I. -I../../include -I$(SDK)/netinclude -I$(SDK)/include -I$(SDK)/os-includeppc

OBJS = SDLnet.o SDLnetTCP.o SDLnetUDP.o SDLnetselect.o

all: libSDL_net.a

libSDL_net.a: $(OBJS)
	rm -f $@
	$(AR) rc $@ $(OBJS)
	$(RANLIB) $@

%.o: %.c SDL_net.h SDLnetsys.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) libSDL_net.a

.PHONY: all clean
