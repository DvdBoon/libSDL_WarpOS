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
#include "SDL_config.h"

#ifndef _SDL_thread_c_h
#define _SDL_thread_c_h

/* Need the definitions of SYS_ThreadHandle */
#if SDL_THREADS_DISABLED
#include "generic/SDL_systhread_c.h"
#elif SDL_THREAD_BEOS
#include "beos/SDL_systhread_c.h"
#elif SDL_THREAD_DC
#include "dc/SDL_systhread_c.h"
#elif SDL_THREAD_OS2
#include "os2/SDL_systhread_c.h"
#elif SDL_THREAD_PTH
#include "pth/SDL_systhread_c.h"
#elif SDL_THREAD_PTHREAD
#include "pthread/SDL_systhread_c.h"
#elif SDL_THREAD_SPROC
#include "irix/SDL_systhread_c.h"
#elif SDL_THREAD_WIN32
#include "win32/SDL_systhread_c.h"
#elif SDL_THREAD_SYMBIAN
#include "symbian/SDL_systhread_c.h"
#elif SDL_THREAD_AMIGAOS
#include "amigaos/SDL_systhread_c.h"
#else
#error Need thread implementation for this platform
#include "generic/SDL_systhread_c.h"
#endif
#include "../main/SDL_error_c.h"

/* This is the system-independent thread info structure */
struct SDL_Thread {
	Uint32 threadid;
	SYS_ThreadHandle handle;
	int status;
	SDL_error errbuf;
	void *data;
	/* Set by the child as its LAST act, before it signals the parent.
	 * SDL_SYS_WaitThread used to rely on the CTRL_F signal alone and
	 * cleared that bit immediately before waiting for it, so a child that
	 * finished first had its signal thrown away and the join never
	 * returned (measured on hardware 6 Dec 2026: a semaphore probe stopped
	 * dead between two steps whose only calls were SDL_WaitThread and
	 * SDL_SemValue, and the task could not be killed).  One bit also
	 * cannot distinguish two children, so two near-simultaneous exits
	 * collapse into one signal and the second join blocks for ever.
	 * This flag is per-thread and is checked rather than the bit, so
	 * neither case can hang.  SDL_CreateThread memsets the whole struct
	 * (SDL_thread.c), so it starts at 0.
	 * It is declared unconditionally on purpose: under #ifdef WARPOS the
	 * struct would change size between translation units that do and do
	 * not see the macro. */
	volatile int exited;
};

/* This is the function called to run a thread */
extern void SDL_RunThread(void *data);

#endif /* _SDL_thread_c_h */
