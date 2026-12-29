/*
    SDL - Simple DirectMedia Layer
    Copyright (C) 1997-2010 Sam Lantinga

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public
    License along with this library; if not, write to the Free
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

    Sam Lantinga
    slouken@libsdl.org

		20040518	SDL_SYS_JoystickOpen() function fixed
				SetJoyPortAttrs() function added to initialize port

		20040515	SDL_SYS_JoystickInit() function fixed
				SDL_SYS_JoystickName() function fixed
				SDL_SYS_JoystickQuit() function fixed
				joystick max number (2) removed
				PrivateJoyAxis 2nd parameters inverted!

		20040505	"inline" include replaced with "proto"

		20040501	LowlevelBase static declaration removed
				Debug lines added
*/
#include "SDL_config.h"

#ifdef SAVE_RCSID
static char rcsid =
 "@(#) $Id$";
#endif

/* This is the system specific header for the SDL joystick API */

#define USE_INLINE_STDARG

#pragma pack(2)
#include <libraries/lowlevel.h>
#define NO_LOWLEVEL_EXT
#include <proto/exec.h>
#include <proto/lowlevel.h>
#include <proto/graphics.h>
#include <powerpc/powerpc.h>
#include <powerpc/powerpc_protos.h>
#pragma pack()
#include "mydebug.h"
#include <stdlib.h>

#include "SDL_error.h"
#include "SDL_events.h"
#include "SDL_joystick.h"
#include "../SDL_sysjoystick.h"
#include "../SDL_joystick_c.h"
#include "SDL_amigajoy.h"

#define PAD_BUTTONS      7
#define JOYSTICK_BUTTONS 2

/* Directions/Axis differences */
#define MOS_PLUS  32767 /* was 127, changed by Henes (20040801) */
#define MOS_MINUS -32768 /* was -127 */

/* Function to scan the system for joysticks.
 * This function should set SDL_numjoysticks to the number of available
 * joysticks.  Joystick 0 should be the system default joystick.
 * It should return 0, or -1 on an unrecoverable fatal error.
 */

struct Library *LowLevelBase = NULL;

static int joy_port[AMIGA_JOY_PORTS];
static int joy_is_pad[AMIGA_JOY_PORTS];
static int joy_count = 0;
static ULONG joy_open = 0;
static ULONG joy_fresh = 0;
static ULONG joy_state[AMIGA_JOY_PORTS];
static struct StickMouse *stick_mouse = NULL;

static const unsigned long joybut[] =
{
	JPF_BUTTON_RED,
	JPF_BUTTON_BLUE,
	JPF_BUTTON_GREEN,
	JPF_BUTTON_YELLOW,
	JPF_BUTTON_PLAY,
	JPF_BUTTON_FORWARD,
	JPF_BUTTON_REVERSE
/*
	JPF_JOY_UP,
	JPF_JOY_DOWN,
	JPF_JOY_LEFT,
	JPF_JOY_RIGHT
*/
};

struct joystick_hwdata
{
	ULONG joystate;
	int port;
	int is_pad;
};

static ULONG CallStickMouse(APTR code, const void *a0, const void *a1, APTR a2, const void *a3)
{
	struct PPCArgs args;

	args.PP_Code      = code;
	args.PP_Offset    = 0;
	args.PP_Flags     = 0;
	args.PP_Stack     = NULL;
	args.PP_StackSize = 0;
	args.PP_Regs[PPREG_A0] = (ULONG)a0;
	args.PP_Regs[PPREG_A1] = (ULONG)a1;
	args.PP_Regs[PPREG_A2] = (ULONG)a2;
	args.PP_Regs[PPREG_A3] = (ULONG)a3;
	return Run68K(&args) == PPERR_SUCCESS ? args.PP_Regs[PPREG_D0] : 0;
}

static void StopStickMouse(void)
{
	struct StickMouse *sm = stick_mouse;

	if(sm)
	{
		stick_mouse = NULL;
		CallStickMouse((APTR)amiga_RemoveStickMouse68k, sm, "input.device", NULL, NULL);
	}
}

static void StartStickMouse(void)
{
	static int stops_at_exit = 0;

	if(!stops_at_exit)
	{
		if(atexit(StopStickMouse) != 0)
			return;
		stops_at_exit = 1;
	}
	if(!stick_mouse)
	{
		stick_mouse = (struct StickMouse *)CallStickMouse((APTR)amiga_AddStickMouse68k,
			"input.device", "intuition.library", (APTR)amiga_StickMouse68k, "SDL joystick");
	}
}

static void SetPortType(int port, ULONG type)
{
	struct TagItem tags[2];

	if(LowLevelBase->lib_Version == 40 && LowLevelBase->lib_Revision < 27)
		return;

	tags[0].ti_Tag  = SJA_Type;
	tags[0].ti_Data = type;
	tags[1].ti_Tag  = TAG_END;
	tags[1].ti_Data = 0;
	SetJoyPortAttrsA(port, tags);
}

static ULONG GetPortState(int port)
{
	const ULONG bit = 1UL << port;

	if(joy_fresh & bit)
	{
		joy_fresh &= ~bit;
		return joy_state[port];
	}
	if(port == AMIGA_MOUSE_PORT && stick_mouse)
	{
		return CallStickMouse((APTR)amiga_ReadStick68k, stick_mouse, LowLevelBase, NULL, NULL);
	}
	return ReadJoyPort(port);
}

ULONG amiga_GetJoyPorts(struct JoyRead *joy, struct Window *window)
{
	int i;

	for(i = 0; i < AMIGA_JOY_PORTS; i++)
	{
		joy->State[i] = 0;
	}
	joy->PortMask   = LowLevelBase ? joy_open : 0;
	joy->StickMouse = stick_mouse;
	joy->Window     = window;
	return joy->PortMask;
}

void amiga_SetJoyStates(const struct JoyRead *joy)
{
	int i;

	for(i = 0; i < AMIGA_JOY_PORTS; i++)
	{
		if(joy->PortMask & (1UL << i))
			joy_state[i] = joy->State[i];
	}
	joy_fresh = joy->PortMask & joy_open;
}

int SDL_SYS_JoystickInit(void)
{
	static const int ports[AMIGA_JOY_PORTS] = { AMIGA_JOYSTICK_PORT, AMIGA_MOUSE_PORT };
	int i;

	D(bug("SDL_SYS_JoystickInit()\n"));

	if (SDL_numjoysticks == 0)
	{
		if (LowLevelBase || (LowLevelBase = OpenLibrary("lowlevel.library",37)))
		{
			joy_count = 0;

			for(i = 0; i < AMIGA_JOY_PORTS; i++)
			{
				const ULONG type = ReadJoyPort(ports[i]) & JP_TYPE_MASK;

				if(type != JP_TYPE_NOTAVAIL && type != JP_TYPE_MOUSE)
				{
					joy_port[joy_count] = ports[i];
					joy_is_pad[joy_count] = (type == JP_TYPE_GAMECTLR);
					joy_count++;
				}
			}

			return joy_count;
		}
		else
		{
			/* failed to open lowlevel.library! */
			SDL_SetError("Unable to open lowlevel.library");
			return 0;
		}
	}
	else
	{
		return SDL_numjoysticks;
	}
}

/* Function to get the device-dependent name of a joystick */
const char *SDL_SYS_JoystickName(int index)
{
	const char *name = NULL;

	D(bug("SDL_SYS_JoystickName()\n"));

	if (LowLevelBase && index >= 0 && index < joy_count)
	{
		name = joy_is_pad[index] ? "Amiga CD32 pad" : "Amiga joystick";
	}
	else
	{
		SDL_SetError("No joystick available with that index");
	}

	return name;
}

/* Function to open a joystick for use.
   The joystick to open is specified by the index field of the joystick.
   This should fill the nbuttons and naxes fields of the joystick structure.
   It returns 0, or -1 if there is an error.
 */

int SDL_SYS_JoystickOpen(SDL_Joystick *joystick)
{
	struct joystick_hwdata *dev;

	D(bug("SDL_SYS_JoystickOpen()"));
	D(bug("Opening joystick %ld\n", joystick->index));

	if(!LowLevelBase)
	{
		if(SDL_SYS_JoystickInit() < 1)
		{
			SDL_SetError("Initialize Joysticks first!");
			return -1;
		}
	}

	if(joystick->index >= joy_count)
	{
		SDL_SetError("No joystick available with that index");
		return -1;
	}

	joystick->hwdata = (struct joystick_hwdata *) malloc(sizeof(*joystick->hwdata));

	if ( joystick->hwdata == NULL )
	{
		SDL_OutOfMemory();
		return -1;
	}

	dev = joystick->hwdata;
	dev->joystate = 0L;
	dev->port     = joy_port[joystick->index];
	dev->is_pad   = ((ReadJoyPort(dev->port) & JP_TYPE_MASK) == JP_TYPE_GAMECTLR);

	if(dev->port != AMIGA_MOUSE_PORT || dev->is_pad)
	{
		SetPortType(dev->port, dev->is_pad ? SJA_TYPE_GAMECTLR : SJA_TYPE_JOYSTK);
	}
	if(dev->port == AMIGA_MOUSE_PORT)
	{
		StartStickMouse();
	}

	joystick->nbuttons = dev->is_pad ? PAD_BUTTONS : JOYSTICK_BUTTONS;
	joystick->nhats = 1;
	joystick->nballs = 0;
	joystick->naxes = 2;

	joy_fresh &= ~(1UL << dev->port);
	joy_open |= 1UL << dev->port;

	return 0;
}

/* Function to update the state of a joystick - called as a device poll.
 * This function shouldn't update the joystick structure directly,
 * but instead should call SDL_PrivateJoystick*() to deliver events
 * and update joystick device state.
 */
void SDL_SYS_JoystickUpdate(SDL_Joystick *joystick)
{
	struct joystick_hwdata *dev = joystick->hwdata;
	ULONG data, type;
	int	i;

	D(bug("SDL_SYS_JoystickUpdate()\n"));

	if(!LowLevelBase)
	{
		if(SDL_SYS_JoystickInit() < 1)
		{
			SDL_SetError("Initialize Joysticks first!");

			return;
		}
	}

	data = GetPortState(dev->port);
	type = data & JP_TYPE_MASK;

	if(type == JP_TYPE_NOTAVAIL)
	{
		return;
	}
	if(dev->port == AMIGA_MOUSE_PORT && !dev->is_pad)
	{
		if(!stick_mouse || (type != JP_TYPE_JOYSTK && type != JP_TYPE_GAMECTLR))
		{
			data = 0;
		}
	}

	/* only send an event when something changed */

	/* hats */
	if((joystick->hwdata->joystate & JP_DIRECTION_MASK) != (data & JP_DIRECTION_MASK))
	{
		if(joystick->nhats)
		{
			Uint8 value_hat = SDL_HAT_CENTERED;

			if(data & JPF_JOY_DOWN)
			{
				value_hat |= SDL_HAT_DOWN;
			}
			else if(data & JPF_JOY_UP)
			{
				value_hat |= SDL_HAT_UP;
			}

			if(data & JPF_JOY_LEFT)
			{
				value_hat |= SDL_HAT_LEFT;
			}
			else if(data & JPF_JOY_RIGHT)
			{
				value_hat |= SDL_HAT_RIGHT;
			}

			SDL_PrivateJoystickHat(joystick, 0, value_hat);
		}
	}

	/* axes */
	{
		if((joystick->hwdata->joystate & (JPF_JOY_DOWN|JPF_JOY_UP)) != (data & (JPF_JOY_DOWN|JPF_JOY_UP)))
		{
			Sint16 value;

			/* UP and DOWN direction */
			if(data & JPF_JOY_DOWN)
			{
				value = MOS_PLUS;
			}
			else if(data & JPF_JOY_UP)
			{
				value = MOS_MINUS;
			}
			else
			{
				value = 0;
			}

			SDL_PrivateJoystickAxis(joystick, 1, value);
		}

		if((joystick->hwdata->joystate & (JPF_JOY_LEFT|JPF_JOY_RIGHT)) != (data & (JPF_JOY_LEFT|JPF_JOY_RIGHT)))
		{
			Sint16 value;

			/* LEFT and RIGHT direction */
			if(data & JPF_JOY_LEFT)
			{
				value = MOS_MINUS;
			}
			else if(data & JPF_JOY_RIGHT)
			{
				value = MOS_PLUS;
			}
			else
			{
				value = 0;
			}

			SDL_PrivateJoystickAxis(joystick, 0, value);
		}
	}

	/* Joy buttons */
	for(i = 0; i < joystick->nbuttons; i++)
	{
		if( (data & joybut[i]) )
		{
			if(!(joystick->hwdata->joystate & joybut[i]))
			{
				SDL_PrivateJoystickButton(joystick, i, SDL_PRESSED);
			}
		}
		else if(joystick->hwdata->joystate & joybut[i])
		{
			SDL_PrivateJoystickButton(joystick, i, SDL_RELEASED);
		}
	}

	joystick->hwdata->joystate = data;
}

/* Function to close a joystick after use */
void SDL_SYS_JoystickClose(SDL_Joystick *joystick)
{
	D(bug("SDL_SYS_JoystickClose()\n"));

	struct joystick_hwdata *dev = joystick->hwdata;

	if(dev)
	{
		joy_open &= ~(1UL << dev->port);
		joy_fresh &= ~(1UL << dev->port);
		if(dev->port == AMIGA_MOUSE_PORT)
		{
			StopStickMouse();
		}
		if(LowLevelBase && (dev->port != AMIGA_MOUSE_PORT || dev->is_pad))
		{
			SetPortType(dev->port, SJA_TYPE_AUTOSENSE);
		}
		free(dev);
		joystick->hwdata = NULL;
	}
	return;
}

/* Function to perform any system-specific joystick related cleanup */
void SDL_SYS_JoystickQuit(void)
{
	D(bug("SDL_SYS_JoystickQuit()\n"));

	if(LowLevelBase)
	{
		StopStickMouse();
		joy_open = 0;
		joy_fresh = 0;
		joy_count = 0;
		CloseLibrary(LowLevelBase);
		LowLevelBase = NULL;
		SDL_numjoysticks = 0;
	}

	return;
}
