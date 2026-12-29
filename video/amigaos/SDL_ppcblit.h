#ifndef _SDL_ppcblit_h
#define _SDL_ppcblit_h

#include "SDL_video.h"
#include "../SDL_blit.h"

#define PPC_PLAIN_MEMORY(surface)	(((surface)->flags & (SDL_HWSURFACE|SDL_PREALLOC)) == 0)

extern int PPC_Fill(SDL_Surface *dst, Uint8 *row, int width, int height, Uint32 color);
extern void PPC_Clear(void *pixels, size_t size);
extern int PPC_Copy(const SDL_BlitInfo *info);
extern int PPC_CopyMasked(const SDL_BlitInfo *info, Uint32 keep, Uint32 set);
extern int PPC_Convert(const SDL_BlitInfo *info, int copy_alpha, int key);
extern int PPC_Pack565(const SDL_BlitInfo *info);
extern int PPC_Pack555(const SDL_BlitInfo *info);

#endif /* _SDL_ppcblit_h */
