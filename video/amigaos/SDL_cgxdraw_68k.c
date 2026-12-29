#pragma pack(push,2)
#include <exec/types.h>
#include <exec/libraries.h>
#include <graphics/gfx.h>
#include <graphics/gfxbase.h>
#include <graphics/rastport.h>
#include <cybergraphx/cybergraphics.h>
#include <proto/graphics.h>
#include <proto/cybergraphics.h>
#pragma pack(pop)

#include "SDL_cgxdraw.h"

__attribute__((section("startup")))
ULONG CGX_LockDraw68k(CGX_DrawJob *job __asm__("a0"))
{
	struct Library *CyberGfxBase = job->CyberGfxBase;
	struct GfxBase *GfxBase = job->GfxBase;
	struct TagItem tags[4];

	job->PixFmt = ~0UL;
	if (!GetCyberMapAttr(job->BitMap, CYBRMATTR_ISCYBERGFX))
		return 0;

	tags[0].ti_Tag  = LBMI_BASEADDRESS;
	tags[0].ti_Data = (ULONG)&job->Base;
	tags[1].ti_Tag  = LBMI_BYTESPERROW;
	tags[1].ti_Data = (ULONG)&job->Pitch;
	tags[2].ti_Tag  = LBMI_PIXFMT;
	tags[2].ti_Data = (ULONG)&job->PixFmt;
	tags[3].ti_Tag  = TAG_DONE;
	tags[3].ti_Data = 0;

	job->PixFmt = 0;
	WaitBlit();
	job->Lock = LockBitMapTagList(job->BitMap, tags);
	return job->Lock ? 1 : 0;
}

__attribute__((section("startup")))
ULONG CGX_UnlockDraw68k(CGX_DrawJob *job __asm__("a0"))
{
	struct Library *CyberGfxBase = job->CyberGfxBase;
	struct GfxBase *GfxBase = job->GfxBase;

	UnLockBitMap(job->Lock);
	if (job->RastPort)
		BltBitMapRastPort(job->BitMap, job->X, job->Y, job->RastPort,
				job->X + job->Left, job->Y + job->Top, job->W, job->H, 0xc0);
	return 1;
}

__attribute__((section("startup")))
ULONG CGX_ShowParts68k(CGX_DrawJob *job __asm__("a0"))
{
	struct Library *CyberGfxBase = job->CyberGfxBase;
	struct GfxBase *GfxBase = job->GfxBase;
	const CGX_DrawPart *part = job->Parts;
	struct TagItem tags[3];
	LONG n;

	if (job->Lock)
		UnLockBitMap(job->Lock);

	for (n = job->NumParts; n > 0; n--, part++) {
		if (part->w && part->h)
			BltBitMapRastPort(job->BitMap, part->x, part->y, job->RastPort,
					part->x + job->Left, part->y + job->Top, part->w, part->h, 0xc0);
	}

	if (!job->Lock)
		return 1;

	tags[0].ti_Tag  = LBMI_BASEADDRESS;
	tags[0].ti_Data = (ULONG)&job->Base;
	tags[1].ti_Tag  = LBMI_BYTESPERROW;
	tags[1].ti_Data = (ULONG)&job->Pitch;
	tags[2].ti_Tag  = TAG_DONE;
	tags[2].ti_Data = 0;

	WaitBlit();
	job->Lock = LockBitMapTagList(job->BitMap, tags);
	return 1;
}
