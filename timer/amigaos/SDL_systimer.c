/*
    SDL - Simple DirectMedia Layer
    Copyright (C) 1997, 1998, 1999, 2000, 2001, 2002  Sam Lantinga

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

#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <time.h>

#if defined(WARPOS)
#pragma pack(2)
#endif

#include <exec/types.h>
#ifdef __SASC
#include <proto/dos.h>
#include <clib/graphics_protos.h>
#include <pragmas/graphics.h>
#include <clib/exec_protos.h>
#include <pragmas/exec.h>
#elif defined(WARPOS) || defined(AROS)
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#else
#include <inline/dos.h>
#include <inline/exec.h>
#include <inline/graphics.h>
#endif

extern struct DosLibrary *DOSBase;
extern struct ExecBase *SysBase;
//static struct GfxBase *GfxBase;

#pragma pack()

#include "mydebug.h"
#include "SDL_error.h"
#include "SDL_timer.h"
#include "../SDL_timer_c.h"

#if defined(DISABLE_THREADS) || defined(FORK_HACK)
#define USE_ITIMER
#endif

/* The first ticks value of the application */

#if !defined(__PPC__) || defined(MORPHOS)
static clock_t start;

// #define USE_SYSTIME

#ifdef USE_SYSTIME
#include <devices/timer.h>
#include <proto/timer.h>

static struct timerequest *TimerIO = NULL;
static struct Device *TimerBase = NULL;
static struct timeval basetime;
static struct MsgPort     *TimerMP = NULL;

static int fallback = 0;

static void close_timer(void)
{
    D(bug("freeing timer resources..."));
    if(TimerIO) {
        CloseDevice((struct IORequest *)TimerIO);
        DeleteIORequest((struct IORequest *)TimerIO);
        TimerIO = NULL;
    }
    if(TimerMP) {
        DeleteMsgPort(TimerMP);
        TimerMP = NULL;
    }
    D(bug("OK\n"));
}
#endif

void SDL_StartTicks(void)
{
#ifndef USE_SYSTIME
	/* Set first ticks value */
	start=clock();
#else
  struct MsgPort     *TimerMP;

  if (TimerBase || fallback) return;
  
  if (!(TimerMP = CreateMsgPort())) {
 	 start=clock();
     fallback = 1;
     return;
  }
  if (!(TimerIO = (struct timerequest *)
              CreateIORequest(TimerMP, sizeof(struct timerequest)))) {
     DeleteMsgPort(TimerMP);
	 start=clock();
     fallback = 1;
     return;
  }
  if (OpenDevice("timer.device", UNIT_VBLANK, &TimerIO->tr_node, 0)) {
      DeleteMsgPort(TimerMP);
      DeleteIORequest((struct IORequest *)TimerIO);
 	  start=clock();
      fallback = 1;
      return;
  }
  TimerBase = TimerIO->tr_node.io_Device;
  D(bug("Timer resource allocated.\n"));

  GetSysTime(&basetime);
#ifndef SHARED_LIB
  atexit(close_timer);
#endif
  
#endif
}

Uint32 SDL_GetTicks (void)
{
#ifdef USE_SYSTIME
    if (fallback) {
#endif
        clock_t ticks;
        
        ticks=clock()-start;

#if CLOCKS_PER_SEC == 1000
        return(ticks);
#else
        return ticks*(1000/CLOCKS_PER_SEC);
#endif  

#ifdef USE_SYSTIME
    }
    else {
        struct timeval tv;
        Uint32 tics;
        
        GetSysTime(&tv);

        tics = (tv.tv_secs - basetime.tv_secs) * 1000 + 
            (tv.tv_micro - basetime.tv_micro)/1000;

        return tics;
    }
#endif
}

void SDL_Delay (Uint32 ms)
{
// Do a busy wait if time is less than 50ms

	if(ms<50)
	{
		clock_t to_wait=clock();

#ifndef __SASC
		ms*=(CLOCKS_PER_SEC/1000);
#endif
		to_wait+=ms;

		while(clock()<to_wait);
	}
	else
	{
		Delay(ms/20);
	}
}

#elif defined(WARPOS)
/* Use the powerpc.library function GetSysTimePPC to get the time */
static ULONG start;

void SDL_StartTicks(void)
{
    /* Set first ticks value */
    struct timeval tval;
    GetSysTimePPC(&tval);
    start = (tval.tv_secs*1000 + tval.tv_micro/1000);
}

Uint32 SDL_GetTicks (void)
{
    ULONG ticks;
    struct timeval tval;
    GetSysTimePPC(&tval);

    ticks = (tval.tv_secs*1000 + tval.tv_micro/1000);

    return (ticks-start); /* return time in ms */
}

void SDL_Delay (Uint32 ms)
{
    /* One WaitTime() replaces what were two bad branches.
     *
     * WaitTime() is powerpc.library LVO -552 (powerpc/powerpc_protos.h:106),
     * it is PPC-native, and its timeout is in MICROSECONDS.  That removes the
     * reason for both of the things this function used to do:
     *
     *   ms <  50  busy-spun on GetSysTimePPC, burning the CPU for the whole
     *             wait.  Only needed because dos.library could not express a
     *             sub-50 ms delay: a dos tick is 20 ms, so Delay(ms/20)
     *             truncates to 0 ticks for 1..19 ms and 1 tick for 20..39.
     *   ms >= 50  called dos.library Delay(ms/20) -- a 68k function, reached
     *             from PPC through Run68K (powerpc_protos.h:44), building a
     *             struct PPCArgs2 whose layout here is fixed under the
     *             #pragma pack(2) at :36.  A crossing per delay, at 20 ms
     *             resolution.
     *
     * RunTimer() below has done it this way since af92519 (5 Feb 2019); this
     * function was simply never given the same treatment, and still carried
     * the original import code from b9e9797.
     *
     * INTERRUPTIBLE BY Ctrl-C, on purpose.  WaitTime()'s first argument is a
     * signal mask, OR'd with SIGF_WAIT inside the library
     * (functionsppc.c:2542 and :2612), so passing SIGBREAKF_CTRL_C makes the
     * wait end either at the deadline or when the user breaks the program.
     *
     * That AmigaDOS `break` really does reach the PPC task -- where WaitTime
     * waits -- was measured on hardware 6 Dec 2026 and NOT assumed; a probe
     * looping WaitTime(SIGBREAKF_CTRL_C, 1000000) saw 0x00001000 returned on
     * the iteration after a `break` and left its loop early.  See the memory
     * note warpos-break-cannot-stop, whose earlier claim that the signal
     * could not cross was wrong.
     *
     * THE SIGNAL IS PUT BACK before returning.  WaitPPC consumes the bits it
     * reports, so without SetSignalPPC() (LVO -480) this function would
     * swallow the user's Ctrl-C and nothing else in the program could ever
     * see it.  Re-asserting it also means a loop built out of SDL_Delay keeps
     * returning at once rather than quietly resuming full-length waits.
     *
     * This does NOT by itself make every program stoppable: a program still
     * has to notice.  SDL_Delay is void, so the only channel it has is the
     * re-asserted signal.
     *
     * Chunked so that chunk * 1000 cannot overflow the ULONG timeout;
     * libgloss/select.c and libgloss/nanosleep.c chunk for the same reason.
     * ms == 0 returns without calling WaitTime at all, because
     * libgloss/usleep.c:39-44 records that timer.device may have trouble with
     * a zero delay (libgloss/select.c:32-33), and no wait is what was asked.
     */

    while (ms > 0)
    {
        Uint32 chunk = (ms > 4000) ? 4000 : ms;
        ULONG  sigs;

        sigs = WaitTime(SIGBREAKF_CTRL_C, chunk * 1000);

        if (sigs & SIGBREAKF_CTRL_C)
        {
            /* raise(SIGINT) REPLACES the SetSignalPPC re-assert that was here,
             * and does strictly more.  Hardware-proved in libgloss/usleep.c on
             * 6 Dec 2026 (see the memory note warpos-ctrlc-bridge): this
             * newlib uses the simulated signal arm -- signal.c:131-163, live
             * because SIGNAL_PROVIDED is undefined -- whose _raise_r looks up
             * ptr->_sig_func[sig] and CALLS it.
             *
             * With a handler installed, that handler runs.  SDL installs one
             * for SIGINT at events/SDL_quit.c:68-78 and it calls
             * SDL_PrivateQuit(), so a `break` becomes a real SDL_QUIT event --
             * which is the whole point, and is what SetSignalPPC could never
             * achieve.  (_raise_r resets the slot to SIG_DFL first, which is
             * why SDL's handler re-arms itself at SDL_quit.c:35-37.)
             *
             * With NO handler it falls to _kill_r -> libgloss kill.c:20-23,
             * which for SIGINT does
             * SignalPPC((struct TaskPPC *)pid, SIGBREAKF_CTRL_C) -- i.e. it
             * puts the bit back on this task by itself, exactly what the old
             * SetSignalPPC line did.  So the re-assert is not lost, it is
             * subsumed; keeping both would leave the bit pending AFTER a
             * handler had already dealt with it and make every later
             * SDL_Delay return at once and raise again.
             *
             * SIGINT and not SIGABRT: kill.c knows only SIGTERM and SIGINT. */
            raise(SIGINT);
            return;
        }

        ms -= chunk;
    }
}


#else

ULONG MY_CLOCKS_PER_SEC;

void PPC_TimerInit(void);
APTR MyTimer;

ULONG start[2];

void SDL_StartTicks(void)
{
	/* Set first ticks value */
	if(!MyTimer)
		PPC_TimerInit();

	PPCGetTimerObject(MyTimer,PPCTIMERTAG_CURRENTTICKS,start);
	start[1]>>=10;
	start[1]|=((result[0]&0x3ff)<<22);
	start[0]>>=10;
}

Uint32 SDL_GetTicks (void)
{
	ULONG result[2];
	PPCGetTimerObject(MyTimer,PPCTIMERTAG_CURRENTTICKS,result);

//	PPCAsr64p(result,10);
// Non va, la emulo:

	result[1]>>=10;
	result[1]|=((result[0]&0x3ff)<<22);

// Non mi interessa piu' result[0]

	return result[1]*1000/MY_CLOCKS_PER_SEC;
}

void SDL_Delay (Uint32 ms)
{
// Do a busy wait if time is less than 50ms

	if(ms<50)
	{
		ULONG to_wait[2],actual[2];
		PPCGetTimerObject(MyTimer,PPCTIMERTAG_CURRENTTICKS,result);
		actual[1]=0;
		to_wait[1]+=ms*1000/MY_CLOCKS_PER_SEC;

		while(actual[1]<to_wait[1])
		{
			PPCGetTimerObject(MyTimer,PPCTIMERTAG_CURRENTTICKS,actual);
		}
	}
	else
	{
		Delay(ms/50);
	}
}

void PPC_TimerInit(void)
{
	struct TagItem tags[]=
		{
			PPCTIMERTAG_CPU,TRUE,
			TAG_DONE,0
		};


	if(MyTimer=PPCCreateTimerObject(tags))
	{
		ULONG result[2];

		PPCGetTimerObject(MyTimer,PPCTIMERTAG_TICKSPERSEC,result);
		D(bug("Timer inizializzato, TPS: %lu - %lu\n",result[0],result[1]));
//		PPCAsr64p(result,10);
		result[1]>>=10;
		result[1]|=((result[0]&0x3ff)<<22);
		result[0]>>=10;

		D(bug("Shiftato TPS: %lu - %lu\n",result[0],result[1]));
		MY_CLOCKS_PER_SEC=result[1];

		PPCGetTimerObject(MyTimer,PPCTIMERTAG_CURRENTTICKS,result);

		D(bug("Current ticks: %lu - %lu\n",result[0],result[1]));
		result[1]>>=10;
		result[1]|=((result[0]&0x3ff)<<22);
		result[0]>>=10;
//		PPCAsr64p(result,10);
		D(bug("Shiftato: %lu - %lu\n",result[0],result[1]));
	}
	else
	{
		D(bug("Errore nell'inizializzazione del timer!\n"));
	}
}

#endif

#include "SDL_thread.h"

/* Data to handle a single periodic alarm */
static int timer_alive = 0;
static SDL_Thread *timer_thread = NULL;

static int RunTimer(void *unused)
{
	D(bug("SYSTimer: Entering RunTimer loop..."));

#ifndef WARPOS
	if(GfxBase==NULL)
		GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",37);
#endif

	while ( timer_alive ) {
		if ( SDL_timer_running ) {
			SDL_ThreadedTimerCheck();
		}
#ifndef WARPOS
		if(GfxBase)
			WaitTOF();  // Check the timer every fifth of seconds. Was SDL_Delay(1)->BusyWait!
		else
			Delay(1);
#else
		WaitTime(0, SDL_timer_running ? SDL_ThreadedTimerWait() * 1000 : 10000);
#endif
	}
	D(bug("SYSTimer: EXITING RunTimer loop..."));
	return(0);
}

/* This is only called if the event thread is not running */
int SDL_SYS_TimerInit(void)
{
	D(bug("Creating thread for the timer (NOITIMER)...\n"));

	timer_alive = 1;
	timer_thread = SDL_CreateThread(RunTimer, NULL);
	if ( timer_thread == NULL )
	{
		D(bug("Creazione del thread fallita...\n"));

		return(-1);
	}
	return(SDL_SetTimerThreaded(1));
}

void SDL_SYS_TimerQuit(void)
{
	timer_alive = 0;
	if ( timer_thread ) {
		SDL_WaitThread(timer_thread, NULL);
		timer_thread = NULL;
	}
}

int SDL_SYS_StartTimer(void)
{
	SDL_SetError("Internal logic error: AmigaOS uses threaded timer");
	return(-1);
}

void SDL_SYS_StopTimer(void)
{
	return;
}
