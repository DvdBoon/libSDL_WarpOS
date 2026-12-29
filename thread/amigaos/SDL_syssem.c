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

/* An implementation of semaphores using mutexes and condition variables */

#include "SDL_error.h"
#include "SDL_thread.h"
#include "SDL_systhread_c.h"
#include "SDL_timer.h"

#ifdef _AROS
#include <stdlib.h>
#endif


struct waitnode
{
	struct MinNode node;
	struct Task   *task;
	ULONG          sigmask;
};

struct SDL_semaphore
{
	struct SignalSemaphore sem;
	/* struct List, not struct MinList.  Every exec list macro used below
	 * (NEWLIST, ADDTAIL, IsListEmpty) names struct List's fields, so a
	 * MinList here forced a (struct List *) cast at four call sites and
	 * type-punned the head.  The pun was SAFE -- lh_Head/lh_Tail/lh_TailPred
	 * sit at offsets 0/4/8 in both, and exec/lists.h names lh_Type and l_pad
	 * nowhere except the struct declaration itself, so no macro can reach the
	 * two bytes that differ -- but it was still formally undefined, and
	 * declaring the real type removes it for two bytes.  The nodes stay
	 * struct MinNode: nothing here reads ln_Type or ln_Name. */
	struct List            waitlist;
	int                    sem_value;
};

#define FALLBACKSIGNAL SIGBREAKB_CTRL_E

#undef D

#define D(x)

/* Create a semaphore, initialized with value */
SDL_sem *SDL_CreateSemaphore(Uint32 initial_value)
{
	SDL_sem *sem;

	D(bug("[SDL] SDL_CreateSemaphore(%ld)\n", initial_value));

	sem = malloc(sizeof(*sem));
	if (sem)
	{
		memset(&sem->sem, 0, sizeof(sem->sem));
#ifdef WARPOS
		if (!InitSemaphore(&sem->sem))
		{
			free(sem);
			SDL_OutOfMemory();
			return NULL;
		}
#else
		InitSemaphore(&sem->sem);
#endif

		NEWLIST(&sem->waitlist);

		sem->sem_value = initial_value;
	}
	else
	{
		SDL_OutOfMemory();
	}

	return sem;
}


void SDL_DestroySemaphore(SDL_sem *sem)
{
	D(bug("[SDL] SDL_DestroySemaphore()\n"));
	D(bug("Destroying semaphore %lx...\n",sem));

	if (sem)
	{

		ObtainSemaphore(&sem->sem);

		/* The sentinel.  This line was always here; what was missing is
		 * that no waiter read it, so the loop below could not end --
		 * SDL_SemWait's condition was `sem_value <= 0', which -1
		 * satisfies, so every waiter it signalled went back to sleep and
		 * stayed in the list.  All three waiting paths now treat a
		 * negative value as "destroyed", leave the list and return -1,
		 * which is what makes this loop terminate. */
		sem->sem_value = -1;

		while (!IsListEmpty(&sem->waitlist))
		{
			struct waitnode *wn;
			int res;

			D(bug("[SDL] bug, semaphore %lx busy!\n", sem));

			for (wn = (struct waitnode *) sem->waitlist.lh_Head;
			     wn->node.mln_Succ;
			     wn = (struct waitnode *) wn->node.mln_Succ)
			{
				Signal(wn->task, wn->sigmask);
			}

			ReleaseSemaphore(&sem->sem);

			res = WaitTime(SIGBREAKF_CTRL_C,10000);

			ObtainSemaphore(&sem->sem);

			if (res & SIGBREAKF_CTRL_C)
			{
				break;
			}
		}

		ReleaseSemaphore(&sem->sem);

#ifdef WARPOS
	FreeSemaphorePPC(&sem->sem);
#endif
	free(sem);
	}
}

int SDL_SemTryWait(SDL_sem *sem)
{
	int retval;

	D(bug("[SDL] SDL_SemTryWait()\n"));

	if (!sem)
	{
		SDL_SetError("Passed a NULL semaphore");
		return -1;
	}

	ObtainSemaphore(&sem->sem);

	if (sem->sem_value > 0)
	{
		--sem->sem_value;
		retval = 0;
	}
	else if (sem->sem_value < 0)
	{
		/* Being destroyed (:112).  "Would block" would be a lie -- it is
		 * never going to stop blocking -- so report the error, the same
		 * answer the two waiting paths now give. */
		retval = -1;
	}
	else
	{
		retval = SDL_MUTEX_TIMEDOUT;
	}

	ReleaseSemaphore(&sem->sem);

	return retval;
}

int SDL_SemWait(SDL_sem *sem)
{
	int retval;
	struct waitnode wn;
	LONG signal;

	D(bug("[SDL] SDL_SemWait(0x%08.8lx) from thread 0x%08.8lx\n", sem, FindTask(NULL)));

	if (!sem)
	{
		SDL_SetError("Passed a NULL semaphore");
		return -1;
	}

	retval = 0;
	signal = -1;

	ObtainSemaphore(&sem->sem);

	D(bug("[SDL] SDL_SemWait(): from thread 0x%08.8lx initial sem_value: %ld\n", FindTask(NULL), sem->sem_value));

	/* `== 0', NOT `<= 0'.  SDL_DestroySemaphore sets sem_value to -1 (:112)
	 * and then signals every waiter to make them leave the list.  With
	 * `<= 0' a woken waiter saw -1, decided it still had nothing, and went
	 * back to sleep -- so the list never emptied and destroy spun on its
	 * 10 ms WaitTime (:130) until a Ctrl-C.  What was MEASURED 6 Dec 2026 is
	 * that `break <proc> all' from the shell did not release a DIFFERENT
	 * hang that day (SDL_SYS_WaitThread's, in SDL_systhread.c) -- `status'
	 * still listed the process afterwards.  This spin was never left
	 * running, so its unkillability is inferred from that, not measured.
	 *
	 * A negative value is unambiguous: searched every sem_value site in
	 * the tree and :112 in destroy is the ONLY one that can make it
	 * negative (:84 takes a Uint32 initial value, the three `--' at :162,
	 * :274 and :454 all run only when it is positive, and :524 in SemPost
	 * increments).  Testing `== 0' also stops a task that arrives DURING
	 * teardown from queueing at all -- it falls straight through to the
	 * -1 below. */
	while (sem->sem_value == 0)
	{
		ULONG sigmask;

		if (signal == -1)
		{
			wn.task = FindTask(NULL);
			signal = AllocSignal(-1);
			if (signal == -1)
			{
				signal = FALLBACKSIGNAL;
				SetSignal(1 << FALLBACKSIGNAL, 0);
			}
			wn.sigmask = 1 << signal;

			ADDTAIL(&sem->waitlist, (struct Node *)&wn);
		}

		D(bug("[SDL] SDL_SemWait(): waiting for semaphore... \n"));

		ReleaseSemaphore(&sem->sem);

		sigmask = Wait(wn.sigmask | SIGBREAKF_CTRL_C);

		ObtainSemaphore(&sem->sem);

		if (sigmask & SIGBREAKF_CTRL_C)
		{
			D(bug("[SDL] SDL_SemWait(): was aborted...\n"));
			retval = -1;
			break;
		}
	}

	/* Leaving the list is what lets destroy finish, and it happens while we
	 * still hold sem->sem -- destroy cannot re-obtain, see the list empty
	 * and free(sem) until we release below, so there is no race with the
	 * free even though we touch sem->sem on the way out. */
	if (signal != -1)
	{
		REMOVE((struct Node *)&wn);

		if (signal != FALLBACKSIGNAL)
		{
			FreeSignal(signal);
		}
	}

	/* Being torn down is an error for the caller, not a successful wait,
	 * and the count must not be decremented past the sentinel. */
	if (sem->sem_value < 0)
	{
		retval = -1;
	}

	if (retval == 0)
	{
		--sem->sem_value;

		D(bug("[SDL] SDL_SemWait(): final sem_value: %ld\n", sem->sem_value));
	}

	ReleaseSemaphore(&sem->sem);
	D(bug("done...\n"));

	return retval;
}

int SDL_SemWaitTimeout(SDL_sem *sem, Uint32 timeout)
{
	int retval;

	D(bug("[SDL] SDL_SemWaitTimeout()\n"));

	if (!sem)
	{
		SDL_SetError("Passed a NULL semaphore");
		return -1;
	}

	/* Try the easy cases first */
	if (timeout == 0)
	{
		return SDL_SemTryWait(sem);
	}
	if (timeout == SDL_MUTEX_MAXWAIT)
	{
		return SDL_SemWait(sem);
	}

	struct waitnode wn;
	LONG signal;
	int  result;
	Uint32 start, elapsed, remain;

	/* `retval' now holds only what WaitTime handed back; `result' is what
	 * this function returns, which SDL_mutex.h:114-116 defines as 0 on
	 * success, SDL_MUTEX_TIMEDOUT on expiry and -1 on error.  They used to
	 * be the same variable, which is how the success path came to return a
	 * raw signal mask -- see the comment above the wait below. */
	retval = 0;
	result = 0;
	signal = -1;

	/* The deadline is fixed HERE, once.  Each pass round the loop below
	 * waits only what is left of it, so a wakeup that does not win the
	 * count can no longer restart the caller's full timeout -- see the
	 * comment on the wait.
	 *
	 * SDL_GetTicks has 1 ms steps here, and that is SDL's own doing, not
	 * the clock's: this port compiles timer/amigaos/SDL_systimer.c:209 (the
	 * `#elif defined(WARPOS)' arm at :197), whose :215 is
	 * `tval.tv_secs*1000 + tval.tv_micro/1000' -- it divides the
	 * microseconds away.  GetSysTimePPC underneath
	 * (powerpclib functionsppc.c:3569) reads the PowerPC time base with
	 * getTBU/getTBL, so its step is one time-base tick, 4/pp_BusClock
	 * seconds, and it hands back whole microseconds in tv_micro (:3600).
	 * 1 ms is the right unit anyway, since `timeout' is in milliseconds;
	 * the truncation is +/-1 ms on a millisecond deadline. */
	start = SDL_GetTicks();

	ObtainSemaphore(&sem->sem);

	/* `== 0' for the same reason as in SDL_SemWait above: -1 means the
	 * semaphore is being destroyed, and a waiter that treats that as
	 * "nothing available yet" stays in the list and traps destroy.  This
	 * path did expire on its own, so it was not the one that hung, but
	 * both must read the sentinel the same way. */
	while (sem->sem_value == 0)
	{
		if (signal == -1)
		{
		wn.task = FindTask(NULL);
		signal = AllocSignal(-1);
			if (signal == -1)
			{
				signal = FALLBACKSIGNAL;
				SetSignal(1 << FALLBACKSIGNAL, 0);
			}
			wn.sigmask = 1 << signal;

			ADDTAIL(&sem->waitlist, (struct Node *)&wn);
		}

		/* THE ONE PLACE THAT DECIDES EXPIRY.  Checked while the
		 * semaphore is still held, so sem_value cannot change under it. */
		elapsed = SDL_GetTicks() - start;
		if (elapsed >= timeout)
		{
			result = SDL_MUTEX_TIMEDOUT;
			break;
		}

		/* HOW LONG IS LEFT, not how long was asked for.  This wait used
		 * to be WaitTime(..., timeout*1000) on every pass, so each time
		 * we woke without winning the count the caller's whole timeout
		 * began again and a contended wait could block for a multiple of
		 * it.  Now the deadline taken before the loop decides, and the
		 * only place that reports expiry is the test above.
		 *
		 * The chunk cap keeps `remain*1000' inside a ULONG: at 4000 ms
		 * that is 4,000,000 us, where the old `timeout*1000' overflowed
		 * for any timeout past about 71 minutes.  A chunk ending early
		 * is not an expiry -- it just sends us round the loop, which is
		 * why the WaitTime result no longer decides anything but Ctrl-C.
		 * 4000 ms matches the chunk SDL_Delay uses in
		 * timer/amigaos/SDL_systimer.c. */
		remain = timeout - elapsed;
		if (remain > 4000)
			remain = 4000;

		ReleaseSemaphore(&sem->sem);

		/* `|', not `||'.  It was a logical OR here, and since wn.sigmask
		 * is always non-zero the whole expression was 1 -- so the wait
		 * watched signal bit 0 and neither its own allocated bit nor
		 * Ctrl-C.  SDL_SemPost's Signal could not wake it and it always
		 * ran the full timeout.  MEASURED on hardware 6 Dec 2026
		 * (semlist-list-483170 step 9): a post at +400 ms into a 3000 ms
		 * wait returned only at 3000 ms.
		 *
		 * WaitTime ORs SIGF_WAIT into the mask itself and strips it from
		 * the result (functionsppc.c:2612 and :2634), so only our own
		 * two bits belong here and a plain expiry comes back as 0. */
		retval = WaitTime(wn.sigmask | SIGBREAKF_CTRL_C, (remain*1000));

		ObtainSemaphore(&sem->sem);

		/* CTRL-C? */
		if (retval & SIGBREAKF_CTRL_C)
		{
			/* -1, as SDL_SemWait does for the same case above, and as
			 * SDL_mutex.h:116 requires.  Returning the mask would be
			 * read as a timeout by SDL_syscond.c:199. */
			result = -1;
			break;
		}

 		/*
		 * Not timed out, someone released the semaphore.
		 * See if we can get it. If we can't, continue waiting.
		 */
	}

	if (signal != -1)
	{
		REMOVE((struct Node *)&wn);

		if (signal != FALLBACKSIGNAL)
		{
			FreeSignal(signal);
		}
		
	}

	/* Success is "the loop ended because sem_value went positive", which is
	 * exactly result == 0.  THE TEST HERE WAS `retval == wn.sigmask', and
	 * that was wrong twice over:
	 *   - when sem_value was already positive on entry the while loop never
	 *     ran, so `signal' is still -1 and wn.sigmask is UNINITIALISED.  The
	 *     count was then taken only if the garbage happened to equal retval
	 *     (0), so the uncontended fast path usually did not decrement at all.
	 *   - it compared a return code against a signal mask, which collide if
	 *     AllocSignal ever hands out bit 0.
	 *
	 * STILL OPEN, deliberately: the timeout is not reduced between
	 * iterations.  If our signal arrives but another waiter has taken the
	 * count, the loop waits the FULL timeout again, so a contended timed
	 * wait can block for a multiple of what the caller asked.  Fixing that
	 * needs the remaining time carried round the loop. */
	if (sem->sem_value < 0)
	{
		result = -1;		/* being destroyed; see SDL_SemWait */
	}

	if (result == 0)
	{
		--sem->sem_value;

		D(bug("[SDL] SDL_SemWaitTimeout(): final sem_value: %ld\n", sem->sem_value));
	}

	ReleaseSemaphore(&sem->sem);

	return result;
}

Uint32 SDL_SemValue(SDL_sem *sem)
{
	int retval;

	D(bug("[SDL] SDL_SemValue()\n"));

	if (!sem)
	{
		SDL_SetError("Passed a NULL semaphore");
		return 0;
	}

	ObtainSemaphoreShared(&sem->sem);
	
	retval = sem->sem_value;

	ReleaseSemaphore(&sem->sem);

	if (retval < 0)
	{
		retval = 0;
	}

	return (Uint32) retval;
}

int SDL_SemPost(SDL_sem *sem)
{
	struct waitnode *wn;

	if (!sem)
	{
		SDL_SetError("Passed a NULL semaphore");
		return -1;
	}

	ObtainSemaphore(&sem->sem);

	D(bug("[SDL] SDL_SemPost(0x%08.8lx): initial sem_value: %ld\n", sem, sem->sem_value));

	#if 1

	/* Wake whatever task happens to be first in the waitlist */
	wn = (struct waitnode *) sem->waitlist.lh_Head;
	if (wn->node.mln_Succ)
	{
		Signal(wn->task, wn->sigmask);
	}

	#else

	for (wn = (struct waitnode *) sem->waitlist.lh_Head;
	     wn->node.mln_Succ;
	     wn = (struct waitnode *) wn->node.mln_Succ)
	{
		Signal(wn->task, wn->sigmask);
	}

	#endif

	++sem->sem_value;

	D(bug("[SDL] SDL_SemPost(): final sem_value: %ld\n", sem->sem_value));

	ReleaseSemaphore(&sem->sem);

	return 0;
}

