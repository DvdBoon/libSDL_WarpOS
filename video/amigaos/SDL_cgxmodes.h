#ifndef _SDL_cgxmodes_h
#define _SDL_cgxmodes_h

struct GfxBase;
struct Library;

#define CGX_MODE_VISUALS 5

typedef struct CGX_ModeSize {
	UWORD w, h;
} CGX_ModeSize;

typedef struct CGX_ModeVisual {
	ULONG Depth;
	ULONG ID;
	ULONG BytesPerPixel;
} CGX_ModeVisual;

typedef struct CGX_ModeJob {
	struct Library *CyberGfxBase;
	struct GfxBase *GfxBase;
	CGX_ModeSize *Sizes;
	ULONG MaxSizes;
	ULONG NumSizes;
	CGX_ModeVisual Visuals[CGX_MODE_VISUALS];
} CGX_ModeJob;

_Static_assert(sizeof(CGX_ModeSize) == 4, "CGX_ModeSize is shared between the 68k and the PPC");
_Static_assert(sizeof(CGX_ModeJob) == 80, "CGX_ModeJob is shared between the 68k and the PPC");

#endif /* _SDL_cgxmodes_h */
