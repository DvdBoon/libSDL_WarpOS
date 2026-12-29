#ifndef _SDL_amigajoy_h
#define _SDL_amigajoy_h

#define AMIGA_MOUSE_PORT    0
#define AMIGA_JOYSTICK_PORT 1
#define AMIGA_JOY_PORTS     2

struct StickMouse;
struct Window;

struct JoyRead {
	ULONG PortMask;
	ULONG State[AMIGA_JOY_PORTS];
	struct StickMouse *StickMouse;
	struct Window *Window;
};

_Static_assert(sizeof(struct JoyRead) == 20, "JoyRead is shared between the 68k and the PPC");

#if defined(__mc68000__)

#include <exec/types.h>
#include <exec/interrupts.h>
#include <hardware/custom.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <libraries/lowlevel.h>

#define PORT_CENTRE_MASK 0x0303

#define STICK_CENTRE 1
#define STICK_PUSHED 2
#define STICK_READY  3

struct StickMouse {
	struct Interrupt Handler;
	struct IntuitionBase *Intuition;
	struct Window *Window;
	UWORD On;
	UWORD IsMouse;
	UWORD Step;
	UWORD Centre;
	UWORD Counter;
	UWORD Fast;
	UWORD Eaten;
};

static __inline UWORD amiga_PortCounter(void)
{
	return ((volatile struct Custom *)0xDFF000)->joy0dat;
}

static __inline ULONG amiga_UpdateStickMouse(struct StickMouse *sm, struct Window *window, ULONG state)
{
	const ULONG type = state & JP_TYPE_MASK;
	const UWORD counter = amiga_PortCounter();

	sm->Window = window;
	if (type == JP_TYPE_NOTAVAIL)
		return state;
	if (type == JP_TYPE_MOUSE)
		sm->IsMouse = 1;
	if (type == JP_TYPE_GAMECTLR) {
		sm->Step = STICK_READY;
	} else if (sm->Step != STICK_READY) {
		if (counter & PORT_CENTRE_MASK) {
			if (sm->Step == STICK_CENTRE)
				sm->Step = STICK_PUSHED;
		} else {
			sm->Step = (sm->Step == STICK_PUSHED && type == JP_TYPE_JOYSTK && counter == sm->Centre) ? STICK_READY : STICK_CENTRE;
			sm->Centre = counter;
		}
	}
	sm->On = !sm->IsMouse && sm->Step == STICK_READY && (type == JP_TYPE_JOYSTK || type == JP_TYPE_GAMECTLR);
	if (sm->On)
		return state;
	return sm->IsMouse ? JP_TYPE_MOUSE : JP_TYPE_UNKNOWN;
}

#else

extern void amiga_StickMouse68k(void);
extern void amiga_AddStickMouse68k(void);
extern void amiga_RemoveStickMouse68k(void);
extern void amiga_ReadStick68k(void);

extern ULONG amiga_GetJoyPorts(struct JoyRead *joy, struct Window *window);
extern void amiga_SetJoyStates(const struct JoyRead *joy);

#endif

#endif /* _SDL_amigajoy_h */
