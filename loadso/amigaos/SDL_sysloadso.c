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

/* System dependent library loading routines: AmigaOS 3.x / WarpOS.
 *
 * There is no dlopen equivalent here.  dos.library offers LoadSeg(), which
 * takes a filename and returns a segment list with no symbol table, and
 * exec.library offers OpenLibrary(), which returns a base reached through
 * negative offsets rather than by name.  Neither can answer
 * SDL_LoadFunction(), which has to map a name to an address.
 *
 * libdll.a can: dllGetProcAddress() does exactly that.  It is not used here
 * because of what it requires of the object being loaded -- a separate
 * executable carrying dllstartup.o, a DLL_ExportSymbols[] array naming every
 * visible symbol by hand, and dllFindResource/dllLoadResource/dllFreeResource,
 * all three of which must resolve or the load is refused.  An object built for
 * any other platform cannot satisfy that, so SDL_LoadObject() could not honour
 * its own contract.
 *
 * These three therefore report failure rather than pretend.  SDL_GetError()
 * carries the reason, which is what a caller reads: see upstream
 * test/testloadso.c, which prints it when either call returns NULL.
 */

#include "SDL_loadso.h"

void *SDL_LoadObject(const char *sofile)
{
	SDL_SetError("Failed loading %s: dynamic object loading is not supported on AmigaOS/WarpOS",
	             sofile ? sofile : "(null)");
	return(NULL);
}

void *SDL_LoadFunction(void *handle, const char *name)
{
	SDL_SetError("Failed loading %s: dynamic object loading is not supported on AmigaOS/WarpOS",
	             name ? name : "(null)");
	return(NULL);
}

void SDL_UnloadObject(void *handle)
{
	/* no-op: SDL_LoadObject() never returns a handle */
	return;
}
