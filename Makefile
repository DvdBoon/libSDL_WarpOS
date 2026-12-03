# Makefile for gcc version of SDL
#
# gcc + GNU binutils only: no vbcc, no vlink.  AR and RL need the Amiga BFD
# backend, from the same binutils tree as the hunk-writing linker.
# AR, RL and SDK can be overridden on the command line.
SDK ?= /gg/ppc-warpos
		  
CC   := ppc-morphos-gcc
AS := as
LD := ld
AR   := ar
RL   := ranlib

# The three *_68k.c files must be 68k code: InputHandler is called by
# input.device, GetMessages68k and Wait68k through Run68K.
# -fno-leading-underscore matches the names the PPC side references.
# -DWARPUP selects SDL_config_warpos.h at include/SDL_config.h:41 (the PPC
# side gets it from --specs=warpup); -DWARPOS keeps SDL_cgxvideo.h on its
# proto/*.h arm.
M68K := m68k-amigaos-gcc
M68KDEFINES = -DWARPUP -DWARPOS -DNO_AMIGADEBUG
M68KFLAGS = -O2 -fno-leading-underscore -I. -Iinclude -Iinclude/SDL -Ivideo/amigaos

CFLAGS = --specs=warpup -mrelocatable -I$(SDK)/os-includeppc -I$(SDK)/include -maltivec -I. -I../include -I./include/ -I./include/SDL -O2 -fomit-frame-pointer
GCCDEFINES = -DNO_AMIGADEBUG -DWARPOS -DSDL_ALTIVEC_COPY -DSDL_ALTIVEC_BLITTERS

GOBJS = audio/SDL_audio.o audio/SDL_audiocvt.o audio/SDL_mixer.o audio/SDL_wave.o audio/amigaos/SDL_ahiaudio.o \
	main/SDL_error.o main/SDL_fatal.o video/SDL_RLEaccel.o video/SDL_blit.o video/SDL_blit_0.o \
	video/SDL_blit_1.o video/SDL_blit_A.o video/SDL_blit_N.o \
	video/SDL_bmp.o video/SDL_cursor.o video/SDL_pixels.o video/SDL_surface.o video/SDL_stretch.o \
	video/SDL_yuv.o video/SDL_yuv_sw.o video/SDL_video.o cpuinfo/SDL_cpuinfo.o \
	timer/amigaos/SDL_systimer.o timer/SDL_timer.o joystick/SDL_joystick.o video/amigaos/SDL_cgxasm.o \
	joystick/amiga/SDL_sysjoystick.o cdrom/SDL_cdrom.o cdrom/amiga/SDL_syscdrom.o events/SDL_quit.o events/SDL_active.o \
	events/SDL_keyboard.o events/SDL_mouse.o events/SDL_resize.o file/SDL_rwops.o main/SDL.o \
	events/SDL_events.o thread/amigaos/SDL_sysmutex.o thread/amigaos/SDL_syssem.o thread/amigaos/SDL_systhread.o thread/amigaos/SDL_thread.o \
	thread/amigaos/SDL_syscond.o video/amigaos/SDL_cgxvideo.o video/amigaos/SDL_cgxmodes.o video/amigaos/SDL_cgximage.o video/amigaos/SDL_amigaevents.o \
	video/amigaos/SDL_amigamouse.o video/amigaos/SDL_cgxgl.o video/amigaos/SDL_cgxwm.o \
	video/amigaos/SDL_cgxyuv.o video/amigaos/SDL_cgxaccel.o video/amigaos/SDL_cgxgl_wrapper.o \
	video/SDL_gamma.o stdlib/SDL_stdlib.o stdlib/SDL_string.o stdlib/SDL_malloc.o stdlib/SDL_getenv.o stdlib/SDL_iconv.o loadso/amigaos/SDL_sysloadso.o

VOBJS = video/amigaos/SDL_cgxwm_68k.o video/amigaos/SDL_amigaevents_68k.o audio/amigaos/SDL_wait_68k.o

%_68k.o: %_68k.c
	$(M68K) $(M68KFLAGS) $(M68KDEFINES) -c $*_68k.c -o $@

%.o: %.c
	$(CC) $(CFLAGS) $(GCCDEFINES) -o $@ -c $*.c

%.ll: %.s
	$(AS) -o $@ $*.s

all: libSDL.a

libSDL.a: $(GOBJS) $(VOBJS)
	-rm -f libSDL.a
	$(AR) cru libSDL.a $(GOBJS) $(VOBJS)
	$(RL) libSDL.a

clean:
	-rm -f $(GOBJS) $(VOBJS) $(VOBJS)
