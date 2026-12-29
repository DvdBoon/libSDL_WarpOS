#include "SDL_config.h"

#ifdef WARPOS

#include "SDL_error.h"
#include "SDL_cgxvideo.h"
#include "SDL_cgxasm.h"

#pragma pack(push,2)
#include <powerpc/powerpc.h>
#include <powerpc/powerpc_protos.h>
#pragma pack(pop)

#include "SDL_cgxdraw.h"
#include "SDL_cgxdraw_c.h"

extern void CGX_LockDraw68k(void);
extern void CGX_UnlockDraw68k(void);
extern void CGX_ShowParts68k(void);

_Static_assert(sizeof(SDL_Rect) == sizeof(CGX_DrawPart), "the 68k reads the list of SDL_Rect");

typedef enum {
	ROW_NONE,
	ROW_COPY,
	ROW_SWAP16,
	ROW_SWAP32,
	ROW_RGB_TO_ARGB,
	ROW_RGB_TO_BGRA
} CGX_Row;

static ULONG CGX_CallDraw(APTR code, CGX_DrawJob *job)
{
	struct PPCArgs args;

	args.PP_Code      = code;
	args.PP_Offset    = 0;
	args.PP_Flags     = 0;
	args.PP_Stack     = NULL;
	args.PP_StackSize = 0;
	args.PP_Regs[PPREG_A0] = (ULONG)job;
	return Run68K(&args) == PPERR_SUCCESS ? args.PP_Regs[PPREG_D0] : 0;
}

static CGX_Row CGX_HowToCopy(_THIS, const SDL_PixelFormat *format)
{
	const ULONG pixfmt = this->hidden->pixfmt;

	if ( format->BytesPerPixel == 1 )
		return (pixfmt == PIXFMT_LUT8 && !swap_pixels) ? ROW_COPY : ROW_NONE;

	if ( format->BytesPerPixel == 2 ) {
		if ( pixfmt < PIXFMT_RGB15 || pixfmt > PIXFMT_BGR16PC )
			return ROW_NONE;
		return this->hidden->swap_bytes ? ROW_SWAP16 : ROW_COPY;
	}

	if ( this->hidden->swap_bytes )
		return ROW_NONE;

	if ( format->BytesPerPixel == 3 && format->Rmask == 0xff0000 ) {
		switch (pixfmt) {
			case PIXFMT_RGB24:
				return ROW_COPY;
			case PIXFMT_ARGB32:
				return ROW_RGB_TO_ARGB;
			case PIXFMT_BGRA32:
				return ROW_RGB_TO_BGRA;
		}
	}
	if ( format->BytesPerPixel == 4 ) {
		switch (pixfmt) {
			case PIXFMT_ARGB32:
				if ( format->Rmask == 0xff0000 )
					return ROW_COPY;
				if ( format->Rmask == 0xff00 )
					return ROW_SWAP32;
				break;
			case PIXFMT_BGRA32:
				if ( format->Rmask == 0xff00 )
					return ROW_COPY;
				if ( format->Rmask == 0xff0000 )
					return ROW_SWAP32;
				break;
			case PIXFMT_RGBA32:
				if ( format->Rmask == 0xff000000 )
					return ROW_COPY;
				break;
		}
	}
	return ROW_NONE;
}

static int CGX_CardBytes(ULONG pixfmt)
{
	if ( pixfmt == PIXFMT_LUT8 )
		return 1;
	if ( pixfmt <= PIXFMT_BGR16PC )
		return 2;
	return (pixfmt == PIXFMT_RGB24 || pixfmt == PIXFMT_BGR24) ? 3 : 4;
}

static void CGX_CopyRows(Uint8 *dst, int dst_pitch, Uint8 *src, int src_pitch, int w, int h, int bytes, CGX_Row how)
{
	for ( ; h > 0; h--, dst += dst_pitch, src += src_pitch ) {
		volatile Uint32 *d = (volatile Uint32 *)dst;
		const Uint8 *s = src;
		int n = w;

		switch (how) {
			case ROW_COPY:
				memcpy(dst, src, w * bytes);
				break;
			case ROW_SWAP16:
				copy_and_swap16(src, dst, w);
				break;
			case ROW_SWAP32:
				copy_and_swap32(src, dst, w);
				break;
			case ROW_RGB_TO_ARGB:
				for ( ; n > 0; n--, s += 3 )
					*d++ = ((Uint32)s[0] << 16) | ((Uint32)s[1] << 8) | s[2];
				break;
			case ROW_RGB_TO_BGRA:
				for ( ; n > 0; n--, s += 3 )
					*d++ = ((Uint32)s[2] << 24) | ((Uint32)s[1] << 16) | ((Uint32)s[0] << 8);
				break;
			default:
				break;
		}
	}
}

static int CGX_Clip(const SDL_Rect *r, int w, int h, int *x0, int *y0, int *x1, int *y1)
{
	*x0 = r->x < 0 ? 0 : r->x;
	*y0 = r->y < 0 ? 0 : r->y;
	*x1 = r->x + r->w > w ? w : r->x + r->w;
	*y1 = r->y + r->h > h ? h : r->y + r->h;
	return *x0 < *x1 && *y0 < *y1;
}

static void CGX_StartJob(CGX_DrawJob *job, struct BitMap *bitmap, struct RastPort *rastport)
{
	job->CyberGfxBase = CyberGfxBase;
	job->GfxBase      = GfxBase;
	job->BitMap       = bitmap;
	job->RastPort     = rastport;
	job->Lock         = NULL;
	job->Base         = 0;
	job->Pitch        = 0;
	job->PixFmt       = 0;
	job->X            = 0;
	job->Y            = 0;
	job->W            = 0;
	job->H            = 0;
	job->Left         = 0;
	job->Top          = 0;
	job->Parts        = NULL;
	job->NumParts     = 0;
}

static int CGX_ShowHardware(_THIS, SDL_Surface *screen, int numrects, SDL_Rect *rects)
{
	CGX_DrawJob job;

	if ( numrects < 1 || !screen->hwdata || !this->hidden->bmap ||
	     screen->hwdata->bmap != this->hidden->bmap )
		return 0;

	CGX_StartJob(&job, this->hidden->bmap, SDL_Window->RPort);
	job.Lock     = screen->hwdata->lock;
	job.Left     = CGX_INNER_LEFT(SDL_Window);
	job.Top      = CGX_INNER_TOP(SDL_Window);
	job.Parts    = (const CGX_DrawPart *)rects;
	job.NumParts = numrects;

	if ( !CGX_CallDraw((APTR)CGX_ShowParts68k, &job) )
		return 0;

	if ( screen->hwdata->lock ) {
		screen->hwdata->lock = job.Lock;
		screen->pixels = job.Lock ? (void *)job.Base : NULL;
	}
	return 1;
}

int CGX_DrawRects(_THIS, int numrects, SDL_Rect *rects)
{
	SDL_Surface *screen = this->screen;
	struct BitMap *bitmap;
	struct RastPort *rastport = NULL;
	SDL_Rect all;
	CGX_DrawJob job;
	CGX_Row how = CGX_HowToCopy(this, screen->format);
	int w = screen->w, h = screen->h;
	int left = w, top = h, right = 0, bottom = 0;
	int x0, y0, x1, y1, i, bytes, direct;

	if ( !SDL_Window )
		return 0;
	if ( screen->flags & SDL_HWSURFACE )
		return CGX_ShowHardware(this, screen, numrects, rects);
	if ( how == ROW_NONE || this->hidden->no_direct || !screen->pixels )
		return 0;

	if ( currently_fullscreen ) {
		bitmap = SDL_RastPort->BitMap;
		if ( w > SDL_Display->Width )
			w = SDL_Display->Width;
		if ( h > SDL_Display->Height )
			h = SDL_Display->Height;
	} else {
		if ( !this->hidden->picture ) {
			this->hidden->picture_whole = 0;
			this->hidden->picture = AllocBitMap(w, h, this->hidden->depth,
					BMF_MINPLANES | BMF_DISPLAYABLE, SDL_Window->RPort->BitMap);
			if ( !this->hidden->picture ) {
				this->hidden->no_direct = 1;
				return 0;
			}
		}
		bitmap = this->hidden->picture;
		rastport = SDL_Window->RPort;
		if ( !this->hidden->picture_whole ) {
			all.x = all.y = 0;
			all.w = w;
			all.h = h;
			rects = &all;
			numrects = 1;
		}
	}

	for ( i = 0; i < numrects; i++ ) {
		if ( !CGX_Clip(&rects[i], w, h, &x0, &y0, &x1, &y1) )
			continue;
		if ( x0 < left )
			left = x0;
		if ( y0 < top )
			top = y0;
		if ( x1 > right )
			right = x1;
		if ( y1 > bottom )
			bottom = y1;
	}
	if ( left >= right || top >= bottom )
		return 1;

	CGX_StartJob(&job, bitmap, rastport);
	if ( rastport ) {
		const int inner_w = SDL_Window->Width - SDL_Window->BorderLeft - SDL_Window->BorderRight;
		const int inner_h = SDL_Window->Height - SDL_Window->BorderTop - SDL_Window->BorderBottom;

		job.X    = left;
		job.Y    = top;
		job.W    = (right > inner_w ? inner_w : right) - left;
		job.H    = (bottom > inner_h ? inner_h : bottom) - top;
		job.Left = CGX_INNER_LEFT(SDL_Window);
		job.Top  = CGX_INNER_TOP(SDL_Window);
		if ( job.W < 1 || job.H < 1 )
			job.RastPort = NULL;
	}

	if ( !CGX_CallDraw((APTR)CGX_LockDraw68k, &job) ) {
		this->hidden->no_direct = (job.PixFmt == ~0UL);
		this->hidden->picture_whole = 0;
		return 0;
	}

	direct = (job.Base && job.PixFmt == this->hidden->pixfmt);
	if ( !direct ) {
		job.RastPort = NULL;
		this->hidden->no_direct = 1;
	} else {
		bytes = CGX_CardBytes(job.PixFmt);
		for ( i = 0; i < numrects; i++ ) {
			if ( !CGX_Clip(&rects[i], w, h, &x0, &y0, &x1, &y1) )
				continue;
			CGX_CopyRows((Uint8 *)job.Base + y0 * job.Pitch + x0 * bytes, job.Pitch,
					(Uint8 *)screen->pixels + y0 * screen->pitch + x0 * screen->format->BytesPerPixel,
					screen->pitch, x1 - x0, y1 - y0, bytes, how);
		}
	}
	CGX_CallDraw((APTR)CGX_UnlockDraw68k, &job);

	this->hidden->picture_whole = (rastport && direct);
	return direct;
}

void CGX_FreePicture(_THIS)
{
	if ( this->hidden->picture ) {
		WaitBlit();
		FreeBitMap(this->hidden->picture);
		this->hidden->picture = NULL;
	}
	this->hidden->no_direct = 0;
	this->hidden->picture_whole = 0;
}

#endif /* WARPOS */
