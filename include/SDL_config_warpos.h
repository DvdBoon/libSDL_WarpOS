/*
    SDL - Simple DirectMedia Layer
    Copyright (C) 1997-2012 Sam Lantinga

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA

    Sam Lantinga
    slouken@libsdl.org
*/

#ifndef _SDL_config_warpos_h
#define _SDL_config_warpos_h

#include "SDL_platform.h"

#pragma pack(push,2)
#include <exec/types.h>
#pragma pack(pop)

 
#ifndef SDL_HAS_64BIT_TYPE
#define SDL_HAS_64BIT_TYPE	1
#endif
#define SDL_BYTEORDER	SDL_BIG_ENDIAN

/* Useful headers */
#define HAVE_SYS_TYPES_H 1
#define HAVE_STDIO_H 1
#define STDC_HEADERS 1
#define HAVE_STDLIB_H 1
#define HAVE_STDARG_H 1
#define HAVE_MALLOC_H 1
#define HAVE_MEMORY_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STDINT_H 1
#define HAVE_CTYPE_H 1
#define HAVE_MATH_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_ALTIVEC_H 1

/* C library functions */
#define HAVE_MALLOC 1
#define HAVE_CALLOC 1
#define HAVE_REALLOC 1
#define HAVE_FREE 1
#define HAVE_ALLOCA 1
#define HAVE_GETENV 1
#define HAVE_QSORT 1
#define HAVE_ABS 1
#define HAVE_BCOPY 1
#define HAVE_MEMSET 1
#define HAVE_MEMCPY 1
#define HAVE_MEMMOVE 1
#define HAVE_MEMCMP 1
#define HAVE_STRLEN 1

#define HAVE_STRLCAT 1
#define HAVE_STRDUP 1
/* These seven were defined, claiming the MSVC functions _strupr, _strlwr,
   _ltoa, _uitoa, _ultoa, _i64toa and _ui64toa exist.  None of them does, so
   SDL_stdinc.h mapped SDL_strupr and friends onto undefined symbols and any
   caller failed to link.  Undefined, so stdlib/SDL_string.c's own versions
   are compiled in instead. */
#undef HAVE__STRUPR
#undef HAVE__STRLWR
#define HAVE_INDEX 1
#define HAVE_STRCHR 1
#define HAVE_STRRCHR 1
#define HAVE_STRSTR 1
#define HAVE_ITOA 1
#undef HAVE__LTOA
#undef HAVE__UITOA
#undef HAVE__ULTOA
#define HAVE_STRTOL 1
#undef HAVE__I64TOA
#undef HAVE__UI64TOA
#define HAVE_STRTOLL 1
#define HAVE_STRTOD 1
#define HAVE_ATOI 1
#define HAVE_ATOF 1
#define HAVE_STRCMP 1
#define HAVE_STRNCMP 1
#define HAVE_STRICMP 1
#define HAVE_STRCASECMP 1
#define HAVE_SSCANF 1
#define HAVE_SNPRINTF 1
#define HAVE_VSNPRINTF 1

#undef HAVE_CLOCK_GETTIME

/* HAVE_SIGNAL_H stays DEFINED (it is set at :51).  It used to be undefined
 * here, which compiled out two things:
 *
 *   events/SDL_quit.c:68-78  installs SDL_HandleSIG for SIGINT and SIGTERM,
 *                            and that handler calls SDL_PrivateQuit() -- so a
 *                            Ctrl-C becomes a real SDL_QUIT event, which is
 *                            how an SDL program is meant to exit.  Reached
 *                            only with SDL_INIT_VIDEO: SDL_QuitInit is called
 *                            from SDL_StartEventLoop (events/SDL_events.c:249)
 *                            which video/SDL_video.c:281 calls.
 *   main/SDL_fatal.c:45-57   installs handlers for SIGSEGV, SIGBUS, SIGFPE and
 *                            SIGQUIT -- the "parachute", armed by
 *                            main/SDL.c:175 unless SDL_INIT_NOPARACHUTE.
 *
 * libcwos.a defines signal, raise, _kill_r and abort (measured with nm), so
 * the references resolve.  Of the six SDL configs that mention this macro
 * (macos, macosx, nds, os2, win32, warpos) warpos was the only one that
 * defined it and then took it away. */
#undef HAVE_UNSETENV
#define HAVE_PUTENV 1
#undef HAVE_SETJMP

/* Enable various audio drivers */
#define SDL_AUDIO_DRIVER_AHI	1

/* Enable various cdrom drivers */
#define SDL_CDROM_AMIGAOS		1

/* Enable various input drivers */
#define SDL_JOYSTICK_AMIGAOS	1

/* Enable various threading systems */
#define SDL_THREAD_AMIGAOS	1

/* Enable various timer systems */
#define SDL_TIMER_AMIGAOS	1

/* Enable various video drivers */
#define SDL_VIDEO_DRIVER_CYBERGRAPHICS	1
#define SDL_VIDEO_DRIVER_AMIGAOS	1

/* Enable OpenGL support */

//#define SDL_VIDEO_OPENGL	1 

/* Enable assembly routines where available */
#define SDL_ASSEMBLY_ROUTINES	1
#define SDL_AMIGA_NOWINDOW 0x10000

#ifdef __cplusplus
extern "C" {
#endif

/* AHI driver external */
extern int has_obtained_spec;

void SDL_AmigaLockWindow(void);
void SDL_AmigaUnlockWindow(void);
struct Window * SDL_AmigaWindowAddr(void);

#ifdef __cplusplus
}
#endif

#endif /* _SDL_config_warpos_h */

