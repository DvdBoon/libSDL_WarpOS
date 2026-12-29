

#include <exec/avl.h>
#include <exec/ports.h>
#ifdef __VBCC__
#include <inline/exec_protos.h>
#else
/* bebbo's own ndk-include/inline/exec_protos.h:15 is written in vbcc syntax
   (__reg("a6")) and its gcc cannot parse it; proto/exec.h is the gcc form. */
#include <proto/exec.h>
#endif

/* Declared at file scope so the parameter below refers to THIS tag and not to
   a fresh type local to the prototype.  Without it gcc warns "'struct
   AHIRequest' declared inside parameter list will not be visible outside of
   this definition or declaration" -- the only 68k warning in the build -- and
   the pointer type could not be checked against the caller's.  A tag
   declaration is enough: the body only casts it to struct IORequest *, so the
   layout is never needed here, and devices/ahi.h is not pulled in. */
struct AHIRequest;

/* The register convention is required: this is called by the OS, not by C.
   vbcc spells it __reg("a0") before the parameter, gcc asm("a0") after it.
   Measured equivalent: both emit move.l d0,(a0) with no stack frame, where
   the plain form emits link.w a5 / movea.l 8(a5),a0. */
#ifdef __VBCC__
void Wait68k( __reg("a0") struct AHIRequest *req, __reg("a1") struct MsgPort *msg )
#else
__attribute__((section("startup")))
void Wait68k( struct AHIRequest *req asm("a0"), struct MsgPort *msg asm("a1") )
#endif
{
	struct ExecBase *SysBase;
	SysBase = *(struct ExecBase **)4L;

	WaitIO((struct IORequest *)req);

	GetMsg(msg);
	GetMsg(msg);
}

__attribute__((section("startup")))
void Play68k( struct AHIRequest *req __asm__("a0"), struct AHIRequest *last __asm__("a1") )
{
	struct ExecBase *SysBase = *(struct ExecBase **)4L;

	SendIO((struct IORequest *)req);
	if (last)
		WaitIO((struct IORequest *)last);
}
