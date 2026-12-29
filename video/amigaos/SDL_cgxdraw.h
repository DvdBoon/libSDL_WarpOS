#ifndef _SDL_cgxdraw_h
#define _SDL_cgxdraw_h

struct BitMap;
struct GfxBase;
struct Library;
struct RastPort;

typedef struct CGX_DrawPart {
	WORD x, y;
	UWORD w, h;
} CGX_DrawPart;

typedef struct CGX_DrawJob {
	struct Library *CyberGfxBase;
	struct GfxBase *GfxBase;
	struct BitMap *BitMap;
	struct RastPort *RastPort;
	APTR Lock;
	ULONG Base;
	ULONG Pitch;
	ULONG PixFmt;
	LONG X;
	LONG Y;
	LONG W;
	LONG H;
	LONG Left;
	LONG Top;
	const CGX_DrawPart *Parts;
	LONG NumParts;
} CGX_DrawJob;

_Static_assert(sizeof(CGX_DrawPart) == 8, "CGX_DrawPart is an SDL_Rect");
_Static_assert(sizeof(CGX_DrawJob) == 64, "CGX_DrawJob is shared between the 68k and the PPC");

#endif /* _SDL_cgxdraw_h */
