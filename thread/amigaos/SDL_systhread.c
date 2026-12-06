/*
    SDL - Simple DirectMedia Layer
    Copyright (C) 1997, 1998, 1999, 2000, 2001  Sam Lantinga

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
*/

#ifdef SAVE_RCSID
static char rcsid =
 "@(#) $Id$";
#endif

/* BeOS thread management routines for SDL */

#include "SDL_error.h"
#include "SDL_mutex.h"
#include "SDL_thread.h"
#include "../SDL_thread_c.h"
#include "../SDL_systhread.h"
#include "mydebug.h"

#ifdef AROS
#include <stdlib.h>
#endif

typedef struct {
	int (*func)(void *);
	void *data;
	SDL_Thread *info;
	struct Task *wait;
#ifdef SHARED_LIB
	APTR LibBase;
#endif
} thread_args;

#ifndef MORPHOS

#if defined(__SASC) && !defined(__PPC__)
__saveds __asm Uint32 RunThread(register __a0 char *args )
#elif defined(__PPC__) || defined(AROS)
Uint32 RunThread(char *args)
#elif !defined(SHARED_LIB) 
Uint32 __saveds RunThread(char *args __asm("a0") )
#else
Uint32 RunThread(char *args __asm("a0") )
#endif
{
	struct Task *Father;
	SDL_Thread  *Info;

#ifndef SHARED_LIB
#ifdef WARPOS
	thread_args *data=(thread_args *)args;
#else
	thread_args *data=(thread_args *)atol(args);
#endif

#else /* SHARED_LIB */
	thread_args *data;
	register APTR base __asm("a6");
	{
		ULONG temp=0;

		while(*args >= '0' && *args <= '9')
			temp = (temp * 10) + (*args++ - '0');

		data=(thread_args *)temp;
	}

	base=data->LibBase;
	mygeta4();
	D(bug("Library base: %lx\n",base));
#endif

	D(bug("Received data: %lx, father:%lx\n", data, data->wait));
	Father=data->wait;

	/* `info' must be read HERE, not after the call.  SDL_RunThread signals
	 * the parent with CTRL_E as soon as it has copied the arguments, and
	 * the parent answers that by doing SDL_free(args) (SDL_thread.c), so
	 * `data' is dangling by the time SDL_RunThread returns -- `Father' is
	 * cached above for exactly the same reason.  The SDL_Thread itself
	 * lives until SDL_WaitThread frees it, so it is safe to touch. */
	Info=data->info;

	SDL_RunThread(data);
	D(bug("Thread exited, signaling father (%lx)...\n",Father));
	/* Order matters: the flag must be visible BEFORE the signal, so a
	 * parent woken by CTRL_F always sees `exited' set. */
	Info->exited=1;
	Signal(Father,SIGBREAKF_CTRL_F);
	D(bug("Thread with data %lx ended\n",data));
	return(0);
}

#else /* Morphos code */

#include <emul/emulinterface.h>

Uint32 RunTheThread(void)
{
	thread_args *data=(thread_args *)atol((char *)REG_A0);
	struct Task *Father;
	SDL_Thread  *Info;

	D(bug("Received data: %lx\n",data));
	Father=data->wait;
	Info=data->info;		/* before SDL_RunThread; see RunThread above */

	SDL_RunThread(data);

	Info->exited=1;			/* must precede the signal */
	Signal(Father,SIGBREAKF_CTRL_F);
	D(bug("Thread with data %lx ended\n",data));
	return(0);
}

struct EmulLibEntry RunThreadStruct=
{
	TRAP_LIB,
	0,
	(ULONG)RunTheThread
};

void *RunThread=&RunThreadStruct;
#endif


int SDL_SYS_CreateThread(SDL_Thread *thread, void *args)
{
	/* Create the thread and go! */
#ifdef WARPOS
	struct TagItem tags[6];
#else
	char buffer[20];
#endif

#ifdef SHARED_LIB
	extern void *myLibPtr;

	((thread_args *)args)->LibBase= myLibPtr;
	D(bug("CreateThread: librarybase %lx\n",myLibPtr));
#endif

	D(bug("Sending %lx to the new thread...\n",args));

#ifdef WARPOS
	/* No string form of the pointer is needed here, and building one was
	 * dead code: `buffer' had exactly one consumer, NP_Arguments in the
	 * CreateNewProcTags call below, which is in the #else arm.  Traced in
	 * the PREPROCESSED unit, not from these #ifdefs: under -DWARPOS the
	 * compiled body held the sprintf and the tag array, and the line marker
	 * jumped from :145 straight past the CreateNewProcTags block, so nothing
	 * ever read the string.  It still cost a call per thread creation and put
	 * `U sprintf' in this object's imports.
	 *
	 * The argument reaches the thread as a POINTER instead: TASKATTR_R3 below
	 * puts it in r3, and RunThread's WARPOS arm casts it straight to
	 * thread_args * with no parsing -- the atol() round-trip is only in the
	 * #else arm, matching where the string was built.
	 *
	 * That also removes the undefined behaviour of printing a void * with
	 * %ld, which could never bite here because the result was unread. */
	 tags[0].ti_Tag = TASKATTR_CODE;                        tags[0].ti_Data = (ULONG)RunThread;
    tags[1].ti_Tag = TASKATTR_NAME;                        tags[1].ti_Data = (ULONG)"SDL subtask";
    tags[2].ti_Tag = TASKATTR_STACKSIZE;                   tags[2].ti_Data = 100000;
    tags[3].ti_Tag = (args ? TASKATTR_R3 : TAG_IGNORE);    tags[3].ti_Data = (ULONG)args;
    tags[4].ti_Tag = TASKATTR_INHERITR2;                   tags[4].ti_Data = TRUE;
    tags[5].ti_Tag = TAG_DONE;                             tags[5].ti_Data = 0;

    thread->handle=CreateTaskPPC(tags);
#else
	/* Here the string IS the argument: RunThread's non-WARPOS arm recovers
	 * the pointer with atol(args).  buffer[20] holds a 32-bit decimal with
	 * room to spare. */
	sprintf(buffer,"%ld",args);

	thread->handle=(struct Task *)CreateNewProcTags(
                    NP_Output, Output(),
                    NP_Input, Input(), 
					NP_Name, (ULONG)"SDL subtask",
					NP_CloseOutput, FALSE,
                    NP_CloseInput, FALSE, 
					NP_StackSize, 20000,
					NP_Entry, (ULONG)RunThread,
					NP_Arguments, (ULONG)buffer,
					TAG_DONE);
#endif

	if(!thread->handle)
	{
		SDL_SetError("Not enough resources to create thread");
		return(-1);
	}

	return(0);
}

void SDL_SYS_SetupThread(void)
{
}

Uint32 SDL_ThreadID(void)
{
	return((Uint32)FindTask(NULL));
}

void SDL_SYS_WaitThread(SDL_Thread *thread)
{
	/* WHAT WAS HERE, and why it hung:
	 *
	 *     SetSignal(0L,SIGBREAKF_CTRL_F|SIGBREAKF_CTRL_C);
	 *     Wait(SIGBREAKF_CTRL_F|SIGBREAKF_CTRL_C);
	 *
	 * RunThread's last act is Signal(Father,SIGBREAKF_CTRL_F), and that
	 * can land before the parent ever reaches this function.  The clear on
	 * the first line then threw the arrived bit away and the Wait on the
	 * second blocked on a signal nobody would send again.
	 *
	 * The wait itself was never the problem: SetSignalPPC maps to
	 * mySetSignalPPC and WaitPPC to myWaitPPC, and
	 * functionsppc.c:1929 is `while(!(maskSig = tc_SigRecvd & signals))',
	 * so WaitPPC returns at once when the bit is already set, and
	 * functionsppc.c:1945 `tc_SigRecvd ^= maskSig' clears only what it
	 * reports.  Dropping the clear is therefore most of the repair.
	 *
	 * One bit still cannot name a thread, though: two children exiting
	 * close together set CTRL_F once between them, and whichever join ran
	 * second would block for ever.  So the condition is the per-thread
	 * flag, and the signal is only what shortens the wait.
	 *
	 * WaitTime rather than Wait, so a signal that is lost or consumed
	 * elsewhere costs a quarter second instead of the process.  It is
	 * powerpc.library's, and functionsppc.c:2612 ORs SIGF_WAIT in itself,
	 * so only our own two bits go in the mask.
	 *
	 * STILL OPEN, and not made worse here: on the CTRL_C escape the caller
	 * (SDL_thread.c SDL_WaitThread) frees the SDL_Thread while the child
	 * may still write thread->status and this flag.  The old code had the
	 * same exposure; closing it needs the ownership rules changed, not
	 * this function. */
	while (!thread->exited)
	{
#ifdef WARPOS
		if (WaitTime(SIGBREAKF_CTRL_F|SIGBREAKF_CTRL_C, 250000)
		    & SIGBREAKF_CTRL_C)
			break;
#else
		if (Wait(SIGBREAKF_CTRL_F|SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)
			break;
#endif
	}
}

void SDL_SYS_KillThread(SDL_Thread *thread)
{
	Signal((struct Task *)thread->handle,SIGBREAKF_CTRL_C);
}
