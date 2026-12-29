# Makefile for gcc version of SDL
#
# gcc + GNU binutils only: no vbcc, no vlink.  AR and RL need the Amiga BFD
# backend, from the same binutils tree as the hunk-writing linker.
# AR, RL and SDK can be overridden on the command line.
SDK ?= /gg/ppc-warpos
		  
CC   := ppc-warpos-gcc
# AS and LD are set below, after BINUTILS -- they used to be bare `as`/`ld`,
# which resolved to the Linux HOST tools.

# AR and RL come from the PATCHED binutils -- the same tree as the hunk-writing
# linker -- not from PATH.  Bare `ar`/`ranlib` resolved to /usr/bin/ar here, the
# host tools, which is not what the comment above asks for.
#
# --target=elf32-powerpc on the archive step: `ar` takes the output format from
# its FIRST member, and in the patched binutils' `amiga` target an archive is an
# Amiga HUNK LIBRARY (bfd/amigaos.c -- amiga_archive_p calls parse_archive_units,
# a hunk-unit scanner).  Measured: creating an archive with a 68k object first and
# no --target gives a file starting 00 00 03 e7 (HUNK_UNIT) that `ar t` reads as 0
# members.  The rule below lists $(GOBJS) before $(VOBJS) so an ELF object is
# first anyway, but --target makes that independent of the order.
#
# These are the patched tools installed under their own prefix, so they cannot
# be confused with the stock ppc-morphos-* set in /gg/bin (binutils 2.33.1,
# target elf32-morphos, which cannot read a hunk object at all).  Measured:
# each one here is byte-identical to the binary in bu-ppc-build, so this is a
# rename, not a different build.
BINUTILS ?= /home/dennis/bu-ppc-install/bin
AR   := $(BINUTILS)/ppc-warpos-ar
RL   := $(BINUTILS)/ppc-warpos-ranlib
ARFLAGS_TARGET ?= --target=elf32-powerpc

# Neither of these is used by the rules below -- nothing builds a .ll and the
# archive is the final product -- but they must not resolve to the host tools.
#
# ppc-warpos-as DOES exist, and an earlier version of this comment said it did
# not.  Measured: $(BINUTILS)/ppc-warpos-as reports GNU assembler 2.46.0 "
# configured for a target of `powerpc-amigaos'", and bu-ppc-build/gas/as-new is
# there too, so gas was built in that tree after all.
#
# It still emits ELF, and so does the stock one: gas/configure.tgt:298 is
#     ppc-*-amigaos*)   fmt=elf ;
# while :299 gives m68k `fmt=amigahunk em=amiga bfd_gas=yes`.  So there is no
# amigahunk object writer for PowerPC in gas at all -- hunk output for this
# target lives only in ld's amiga emulation (ld/configure.tgt:493) and the
# ELF->hunk relocation switch at bfd/amigaoslink.c:1061-1079.  Both assemblers
# were measured on the same .s: file format elf32-powerpc either way.
#
# This variable does not reach the compiler anyway: the gcc driver calls its
# own assembler, /gg/ppc-morphos/bin/as (binutils 2.33.1, target ppc-morphos),
# as `ppc-morphos-gcc -print-prog-name=as` reports.  Whether building with the
# 2.46 assembler instead would change the objects has NOT been tested.
AS   := $(BINUTILS)/ppc-warpos-as
LD   := $(BINUTILS)/ppc-warpos-ld

# The three *_68k.c files must be 68k code: InputHandler is called by
# input.device, GetMessages68k and Wait68k through Run68K.
# -fno-leading-underscore matches the names the PPC side references.
# -DWARPUP selects SDL_config_warpos.h at include/SDL_config.h:41; -DWARPOS
# keeps SDL_cgxvideo.h on its proto/*.h arm.
#
# The PPC side passes neither on the command line.  ppc-warpos-gcc
# predefines WARPUP itself, in its own CPP_OS_DEFAULT_SPEC: measured
# 20 Dec 2026, `-dumpspecs` line 153 carries -DWARPUP, and `-dM -E` with no
# flags at all prints `#define WARPUP 1`.  GCCDEFINES below supplies
# -DWARPOS.  An earlier version of this comment said the PPC side got
# WARPUP from --specs=warpup; that flag is no longer in CFLAGS, and the
# archive built without it compared byte-identical to the installed one,
# all 62 members.  Whether the spec string is inherited verbatim from the
# MorphOS driver was not checked.
M68K := m68k-amigaos-gcc
M68KDEFINES = -DWARPUP -DWARPOS -DNO_AMIGADEBUG
# The newest m68k tree's ndk-include has NO exec/avl.h (measured ABSENT; the
# older Windows tree has it at 1026 b) and SDL_amigaevents_68k.c:30 includes it.
# -idirafter places this AFTER the system dirs, so everything the newer tree
# does have still comes from the newer tree and only the gap falls back.
M68K_FALLBACK_INC ?= /mnt/d/amiga-gcc/m68k-amigaos/ndk-include
M68KFLAGS = -O2 -fno-leading-underscore -I. -Iinclude -Iinclude/SDL -Ivideo/amigaos -idirafter $(M68K_FALLBACK_INC)

CFLAGS = -mrelocatable -I$(SDK)/os-includeppc -I$(SDK)/include -maltivec -fno-tree-vectorize -I. -I../include -I./include/ -I./include/SDL -O2 -fomit-frame-pointer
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
	video/amigaos/SDL_cgxyuv.o video/amigaos/SDL_cgxaccel.o video/amigaos/SDL_cgxdraw.o video/amigaos/SDL_ppcblit.o video/amigaos/SDL_cgxgl_wrapper.o \
	video/SDL_gamma.o stdlib/SDL_stdlib.o stdlib/SDL_string.o stdlib/SDL_malloc.o stdlib/SDL_getenv.o stdlib/SDL_iconv.o loadso/amigaos/SDL_sysloadso.o

VOBJS = video/amigaos/SDL_cgxwm_68k.o video/amigaos/SDL_cgxdraw_68k.o video/amigaos/SDL_cgxmodes_68k.o video/amigaos/SDL_amigaevents_68k.o video/amigaos/SDL_amigamouse_68k.o joystick/amiga/SDL_amigajoy_68k.o audio/amigaos/SDL_wait_68k.o

%_68k.o: %_68k.c
	$(M68K) $(M68KFLAGS) $(M68KDEFINES) -MMD -MP -c $*_68k.c -o $@

%.o: %.c
	$(CC) $(CFLAGS) $(GCCDEFINES) -MMD -MP -o $@ -c $*.c

%.ll: %.s
	$(AS) -o $@ $*.s

all: libSDL.a

libSDL.a: $(GOBJS) $(VOBJS)
	-rm -f libSDL.a
	$(AR) $(ARFLAGS_TARGET) cru libSDL.a $(GOBJS) $(VOBJS)
	$(RL) libSDL.a

clean:
	-rm -f $(GOBJS) $(VOBJS) $(GOBJS:.o=.d) $(VOBJS:.o=.d)

# Generated by -MMD above: one .d per object, naming the headers it used.
# Without this a header edit leaves every object looking up to date.
-include $(GOBJS:.o=.d)
-include $(VOBJS:.o=.d)
