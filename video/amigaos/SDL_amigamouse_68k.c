#pragma pack(push,2)
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/io.h>
#include <exec/memory.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#pragma pack(pop)

#define HUNK0 __attribute__((section("startup")))

HUNK0
ULONG amiga_WarpPointer68k(struct Window *window __asm__("a0"),
		CONST_STRPTR device __asm__("a1"),
		LONG x __asm__("d0"),
		LONG y __asm__("d1"))
{
	struct ExecBase *SysBase = *(struct ExecBase **)4L;
	struct MsgPort *port;
	struct IOStdReq *req;
	struct InputEvent event;
	struct IEPointerPixel pos;
	ULONG done = 0;

	if (!(window->Flags & WFLG_WINDOWACTIVE))
		return 1;

	port = CreateMsgPort();
	req = port ? (struct IOStdReq *)CreateIORequest(port, sizeof(struct IOStdReq)) : NULL;
	if (req && OpenDevice(device, 0, (struct IORequest *)req, 0) == 0) {
		pos.iepp_Screen     = window->WScreen;
		pos.iepp_Position.X = (WORD)(window->LeftEdge + window->BorderLeft + x);
		pos.iepp_Position.Y = (WORD)(window->TopEdge + window->BorderTop + y);

		event.ie_NextEvent    = NULL;
		event.ie_Class        = IECLASS_NEWPOINTERPOS;
		event.ie_SubClass     = IESUBCLASS_PIXEL;
		event.ie_Code         = IECODE_NOBUTTON;
		event.ie_Qualifier    = 0;
		event.ie_EventAddress = (APTR)&pos;

		req->io_Command = IND_WRITEEVENT;
		req->io_Data    = (APTR)&event;
		req->io_Length  = sizeof(event);
		done = DoIO((struct IORequest *)req) == 0;
		CloseDevice((struct IORequest *)req);
	}
	if (req)
		DeleteIORequest((struct IORequest *)req);
	if (port)
		DeleteMsgPort(port);
	return done;
}

HUNK0
ULONG amiga_SetMoves68k(struct Window *window __asm__("a0"),
		struct IntuitionBase *IntuitionBase __asm__("a1"),
		ULONG flags __asm__("d0"),
		ULONG queue __asm__("d1"))
{
	struct ExecBase *SysBase = *(struct ExecBase **)4L;
	struct Node *node, *next;
	ULONG done;

	Forbid();
	if (window->UserPort && ((window->IDCMPFlags ^ flags) & IDCMP_DELTAMOVE)) {
		for (node = window->UserPort->mp_MsgList.lh_Head; (next = node->ln_Succ) != NULL; node = next) {
			struct IntuiMessage *msg = (struct IntuiMessage *)node;

			if (msg->IDCMPWindow != window)
				continue;
			if (msg->Class == IDCMP_MOUSEMOVE) {
				Remove(node);
				ReplyMsg((struct Message *)node);
			} else {
				msg->MouseX = window->MouseX;
				msg->MouseY = window->MouseY;
			}
		}
	}
	SetMouseQueue(window, queue);
	done = ModifyIDCMP(window, flags) ? 1 : 0;
	Permit();
	return done;
}
