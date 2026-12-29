#include "SDL_config.h"

#ifdef WARPUP

#include "SDL_ppcblit.h"

#define PPC_LINE	32
#define PPC_SHORT	64
#define PPC_MEDIUM	128

#define PPC_NEW_LINE(p)	__asm__ __volatile__("dcbz 0,%0" : : "r" (p) : "memory")
#define PPC_INLINE	static __inline__ __attribute__((always_inline))

typedef double PPC_Pair __attribute__((may_alias));
typedef Uint32 PPC_Word __attribute__((may_alias));
typedef Uint16 PPC_Half __attribute__((may_alias));

typedef struct
{
	Uint32 mask[4];
	int turn[4];
	int parts;
	Uint32 set;
} PPC_Plan;

static void PPC_ClearRow(Uint8 *p, size_t size)
{
	const size_t head = (size_t)(0 - (uintptr_t)p) & (PPC_LINE - 1);

	if ( size >= PPC_SHORT ) {
		SDL_memset(p, 0, head);
		p += head;
		size -= head;
		for ( ; size >= PPC_LINE; size -= PPC_LINE ) {
			PPC_NEW_LINE(p);
			p += PPC_LINE;
		}
	}
	SDL_memset(p, 0, size);
}

static void PPC_FillRow(Uint8 *p, int size, Uint32 color, double pair)
{
	if ( (uintptr_t)p & 1 ) {
		*p++ = (Uint8)color;
		--size;
	}
	if ( (uintptr_t)p & 2 ) {
		*(PPC_Half *)p = (Uint16)color;
		p += 2;
		size -= 2;
	}
	if ( (uintptr_t)p & 4 ) {
		*(PPC_Word *)p = color;
		p += 4;
		size -= 4;
	}
	while ( (uintptr_t)p & (PPC_LINE - 1) ) {
		*(PPC_Pair *)p = pair;
		p += 8;
		size -= 8;
	}
	for ( ; size >= PPC_LINE; size -= PPC_LINE ) {
		PPC_Pair *line = (PPC_Pair *)p;

		PPC_NEW_LINE(p);
		line[0] = pair;
		line[1] = pair;
		line[2] = pair;
		line[3] = pair;
		p += PPC_LINE;
	}
	for ( ; size >= 8; size -= 8 ) {
		*(PPC_Pair *)p = pair;
		p += 8;
	}
	if ( size & 4 ) {
		*(PPC_Word *)p = color;
		p += 4;
	}
	if ( size & 2 ) {
		*(PPC_Half *)p = (Uint16)color;
		p += 2;
	}
	if ( size & 1 ) {
		*p = (Uint8)color;
	}
}

void PPC_Clear(void *pixels, size_t size)
{
	PPC_ClearRow((Uint8 *)pixels, size);
}

int PPC_Fill(SDL_Surface *dst, Uint8 *row, int width, int height, Uint32 color)
{
	const int bpp = dst->format->BytesPerPixel;
	const int size = width * bpp;
	union { Uint32 word[2]; double pair; } fill;
	double pair;

	if ( !PPC_PLAIN_MEMORY(dst) || size < PPC_MEDIUM ) {
		return(0);
	}
	if ( !color ) {
		while ( height-- > 0 ) {
			PPC_ClearRow(row, size);
			row += dst->pitch;
		}
		return(1);
	}
	switch ( bpp ) {
	    case 1:
		color = (color & 0xFF) * 0x01010101;
		break;
	    case 2:
		color = (color << 16) | (color & 0xFFFF);
		break;
	    case 4:
		break;
	    default:
		return(0);
	}
	if ( ((uintptr_t)row | dst->pitch) & (bpp - 1) ) {
		return(0);
	}
	fill.word[0] = color;
	fill.word[1] = color;
	pair = fill.pair;
	__asm__ __volatile__("" : "+f" (pair));
	while ( height-- > 0 ) {
		PPC_FillRow(row, size, color, pair);
		row += dst->pitch;
	}
	return(1);
}

static int PPC_Apart(const SDL_BlitInfo *info)
{
	const int src_size = info->s_width * info->src->BytesPerPixel + info->s_skip;
	const int dst_size = info->d_width * info->dst->BytesPerPixel + info->d_skip;

	return info->d_plain &&
	       (info->s_pixels >= info->d_pixels + info->d_height * dst_size ||
	        info->d_pixels >= info->s_pixels + info->d_height * src_size);
}

static void PPC_CopyRow(Uint8 *dst, const Uint8 *src, int size)
{
	if ( ((uintptr_t)dst ^ (uintptr_t)src) & 3 ) {
		SDL_memcpy(dst, src, size);
		return;
	}
	while ( (uintptr_t)dst & 3 ) {
		*dst++ = *src++;
		--size;
	}
	while ( (uintptr_t)dst & (PPC_LINE - 1) ) {
		*(PPC_Word *)dst = *(const PPC_Word *)src;
		dst += 4;
		src += 4;
		size -= 4;
	}
	for ( ; size >= PPC_LINE; size -= PPC_LINE ) {
		const PPC_Pair *from = (const PPC_Pair *)src;
		PPC_Pair *to = (PPC_Pair *)dst;
		double a = from[0];
		double b = from[1];
		double c = from[2];
		double d = from[3];

		__asm__ __volatile__("dcbz 0,%4" : "+f" (a), "+f" (b), "+f" (c), "+f" (d) : "r" (to) : "memory");
		to[0] = a;
		to[1] = b;
		to[2] = c;
		to[3] = d;
		src += PPC_LINE;
		dst += PPC_LINE;
	}
	for ( ; size >= 4; size -= 4 ) {
		*(PPC_Word *)dst = *(const PPC_Word *)src;
		dst += 4;
		src += 4;
	}
	while ( size-- > 0 ) {
		*dst++ = *src++;
	}
}

int PPC_Copy(const SDL_BlitInfo *info)
{
	const int size = info->d_width * info->dst->BytesPerPixel;
	const Uint8 *src = info->s_pixels;
	Uint8 *dst = info->d_pixels;
	int h = info->d_height;

	if ( size < PPC_SHORT || !PPC_Apart(info) ) {
		return(0);
	}
	while ( h-- > 0 ) {
		PPC_CopyRow(dst, src, size);
		src += size + info->s_skip;
		dst += size + info->d_skip;
	}
	return(1);
}

int PPC_CopyMasked(const SDL_BlitInfo *info, Uint32 keep, Uint32 set)
{
	const Uint8 *src = info->s_pixels;
	Uint8 *dst = info->d_pixels;
	const int src_pitch = info->d_width * 4 + info->s_skip;
	const int dst_pitch = info->d_width * 4 + info->d_skip;
	int h = info->d_height;

	if ( info->d_width < PPC_SHORT / 4 || !PPC_Apart(info) ||
	     (((uintptr_t)src | (uintptr_t)dst | src_pitch | dst_pitch) & 3) ) {
		return(0);
	}
	while ( h-- > 0 ) {
		const Uint32 *s = (const Uint32 *)src;
		Uint32 *d = (Uint32 *)dst;
		int n = info->d_width;

		for ( ; (uintptr_t)d & (PPC_LINE - 1); --n ) {
			*d++ = (*s++ & keep) | set;
		}
		for ( ; n >= 8; n -= 8 ) {
			const Uint32 p0 = (s[0] & keep) | set, p1 = (s[1] & keep) | set;
			const Uint32 p2 = (s[2] & keep) | set, p3 = (s[3] & keep) | set;
			const Uint32 p4 = (s[4] & keep) | set, p5 = (s[5] & keep) | set;
			const Uint32 p6 = (s[6] & keep) | set, p7 = (s[7] & keep) | set;

			PPC_NEW_LINE(d);
			d[0] = p0;
			d[1] = p1;
			d[2] = p2;
			d[3] = p3;
			d[4] = p4;
			d[5] = p5;
			d[6] = p6;
			d[7] = p7;
			s += 8;
			d += 8;
		}
		while ( n-- > 0 ) {
			*d++ = (*s++ & keep) | set;
		}
		src += src_pitch;
		dst += dst_pitch;
	}
	return(1);
}

static int PPC_Channel(Uint32 mask, int shift, int loss)
{
	return loss <= 8 && shift < 32 && mask == (Uint32)(0xFF >> loss) << shift;
}

static int PPC_Known(const SDL_PixelFormat *f)
{
	if ( f->palette || f->BytesPerPixel < 2 || f->BytesPerPixel > 4 ||
	     !PPC_Channel(f->Rmask, f->Rshift, f->Rloss) || !PPC_Channel(f->Gmask, f->Gshift, f->Gloss) ||
	     !PPC_Channel(f->Bmask, f->Bshift, f->Bloss) || !PPC_Channel(f->Amask, f->Ashift, f->Aloss) ) {
		return(0);
	}
	return f->BytesPerPixel != 3 ||
	       (!f->Amask && !((f->Rshift | f->Gshift | f->Bshift) & 7) && !(f->Rloss | f->Gloss | f->Bloss) &&
	        (f->Rmask | f->Gmask | f->Bmask) == 0xFFFFFF);
}

static void PPC_AddPart(PPC_Plan *plan, Uint32 mask, int src_shift, int src_loss, int dst_shift, int dst_loss)
{
	const int turn = (dst_shift + src_loss - dst_loss - src_shift) & 31;
	int i;

	if ( dst_loss > src_loss ) {
		mask &= ~((((Uint32)1 << (dst_loss - src_loss)) - 1) << src_shift);
	}
	if ( !mask ) {
		return;
	}
	for ( i = 0; i < plan->parts && plan->turn[i] != turn; ++i ) {
	}
	if ( i == plan->parts ) {
		plan->turn[i] = turn;
		++plan->parts;
	}
	plan->mask[i] |= mask;
}

PPC_INLINE Uint32 PPC_Turn(Uint32 x, int n)
{
	return (x << n) | (x >> ((32 - n) & 31));
}

PPC_INLINE Uint32 PPC_Get(const Uint8 *p, const int get)
{
	if ( get == 2 ) {
		return *(const PPC_Half *)p;
	}
	if ( get == 3 ) {
		return ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | p[2];
	}
	return *(const PPC_Word *)p;
}

PPC_INLINE void PPC_Put(Uint8 *p, Uint32 pixel, const int put)
{
	if ( put == 2 ) {
		*(PPC_Half *)p = (Uint16)pixel;
	} else if ( put == 3 ) {
		p[0] = (Uint8)(pixel >> 16);
		p[1] = (Uint8)(pixel >> 8);
		p[2] = (Uint8)pixel;
	} else {
		*(PPC_Word *)p = pixel;
	}
}

PPC_INLINE void PPC_ConvertRows(const SDL_BlitInfo *info, const PPC_Plan *plan, const int parts, const int key, const int get, const int put)
{
	const Uint32 m0 = plan->mask[0], m1 = plan->mask[1], m2 = plan->mask[2], m3 = plan->mask[3];
	const int t0 = plan->turn[0], t1 = plan->turn[1], t2 = plan->turn[2], t3 = plan->turn[3];
	const Uint32 set = plan->set;
	const Uint32 mask = ~info->src->Amask, ckey = info->src->colorkey & mask;
	const int line = PPC_LINE / put;
	const int clean = !key && put != 3 && info->d_width >= 2 * line && PPC_Apart(info) &&
	                  !(((uintptr_t)info->d_pixels | info->d_skip) & (put - 1));
	const Uint8 *src = info->s_pixels;
	Uint8 *dst = info->d_pixels;
	int h = info->d_height;

#define PPC_PIXEL()							\
	{								\
		const Uint32 p = PPC_Get(src, get);			\
									\
		if ( !key || (p & mask) != ckey ) {			\
			Uint32 q = PPC_Turn(p & m0, t0) | PPC_Turn(p & m1, t1) | set; \
									\
			if ( parts > 2 ) {				\
				q |= PPC_Turn(p & m2, t2);		\
			}						\
			if ( parts > 3 ) {				\
				q |= PPC_Turn(p & m3, t3);		\
			}						\
			PPC_Put(dst, q, put);				\
		}							\
		src += get;						\
		dst += put;						\
	}

	while ( h-- > 0 ) {
		int n = info->d_width;

		if ( clean ) {
			for ( ; (uintptr_t)dst & (PPC_LINE - 1); --n ) {
				PPC_PIXEL();
			}
			for ( ; n >= line; n -= line ) {
				int i;

				PPC_NEW_LINE(dst);
				for ( i = line / 4; i > 0; --i ) {
					PPC_PIXEL();
					PPC_PIXEL();
					PPC_PIXEL();
					PPC_PIXEL();
				}
			}
		}
		for ( ; n >= 4; n -= 4 ) {
			PPC_PIXEL();
			PPC_PIXEL();
			PPC_PIXEL();
			PPC_PIXEL();
		}
		for ( ; n > 0; --n ) {
			PPC_PIXEL();
		}
		src += info->s_skip;
		dst += info->d_skip;
	}
}

#define PPC_CONVERTER(name, parts, key, get, put)				\
static __attribute__((noinline)) void name(const SDL_BlitInfo *info, const PPC_Plan *plan) \
{										\
	PPC_ConvertRows(info, plan, parts, key, get, put);			\
}

#define PPC_BOTH(name, parts, get, put)		\
PPC_CONVERTER(name, parts, 0, get, put)		\
PPC_CONVERTER(name##Key, parts, 1, get, put)

#define PPC_ALL_PARTS(name, get, put)		\
PPC_BOTH(name##_2, 2, get, put)			\
PPC_BOTH(name##_3, 3, get, put)			\
PPC_BOTH(name##_4, 4, get, put)

PPC_ALL_PARTS(PPC_16to16, 2, 2)
PPC_ALL_PARTS(PPC_16to32, 2, 4)
PPC_ALL_PARTS(PPC_32to16, 4, 2)
PPC_ALL_PARTS(PPC_32to32, 4, 4)
PPC_BOTH(PPC_16to24, 3, 2, 3)
PPC_BOTH(PPC_24to16, 3, 3, 2)
PPC_BOTH(PPC_24to24, 3, 3, 3)
PPC_BOTH(PPC_24to32, 3, 3, 4)
PPC_BOTH(PPC_32to24, 3, 4, 3)

typedef void (*PPC_Rows)(const SDL_BlitInfo *info, const PPC_Plan *plan);

#define PPC_NAMES(name)	{ { name##_2, name##_2Key }, { name##_3, name##_3Key }, { name##_4, name##_4Key } }
#define PPC_SAME(name)	{ { name, name##Key }, { name, name##Key }, { name, name##Key } }

static const PPC_Rows PPC_Converters[3][3][3][2] = {
	{ PPC_NAMES(PPC_16to16), PPC_SAME(PPC_16to24), PPC_NAMES(PPC_16to32) },
	{ PPC_SAME(PPC_24to16), PPC_SAME(PPC_24to24), PPC_SAME(PPC_24to32) },
	{ PPC_NAMES(PPC_32to16), PPC_SAME(PPC_32to24), PPC_NAMES(PPC_32to32) }
};

int PPC_Convert(const SDL_BlitInfo *info, int copy_alpha, int key)
{
	const SDL_PixelFormat *s = info->src;
	const SDL_PixelFormat *d = info->dst;
	PPC_Plan plan;

	if ( !PPC_Known(s) || !PPC_Known(d) ) {
		return(0);
	}
	SDL_memset(&plan, 0, sizeof(plan));
	PPC_AddPart(&plan, s->Rmask, s->Rshift, s->Rloss, d->Rshift, d->Rloss);
	PPC_AddPart(&plan, s->Gmask, s->Gshift, s->Gloss, d->Gshift, d->Gloss);
	PPC_AddPart(&plan, s->Bmask, s->Bshift, s->Bloss, d->Bshift, d->Bloss);
	if ( copy_alpha ) {
		PPC_AddPart(&plan, s->Amask, s->Ashift, s->Aloss, d->Ashift, d->Aloss);
	} else if ( d->Amask ) {
		plan.set = (Uint32)(s->alpha >> d->Aloss) << d->Ashift;
	}
	PPC_Converters[s->BytesPerPixel - 2][d->BytesPerPixel - 2][plan.parts > 2 ? plan.parts - 2 : 0][key != 0](info, &plan);
	return(1);
}

#define PPC_888_565(p)	((((p) >> 8) & 0xF800) | (((p) >> 5) & 0x07E0) | (((p) >> 3) & 0x001F))
#define PPC_888_555(p)	((((p) >> 9) & 0x7C00) | (((p) >> 6) & 0x03E0) | (((p) >> 3) & 0x001F))

#define PPC_PACKER(name, pack)							\
int name(const SDL_BlitInfo *info)						\
{										\
	const Uint8 *src = info->s_pixels;					\
	Uint8 *dst = info->d_pixels;						\
	const int src_pitch = info->d_width * 4 + info->s_skip;			\
	const int dst_pitch = info->d_width * 2 + info->d_skip;			\
	int h = info->d_height;							\
										\
	if ( info->d_width * 2 < PPC_MEDIUM || !PPC_Apart(info) ||		\
	     (((uintptr_t)src | src_pitch) & 3) || (((uintptr_t)dst | dst_pitch) & 1) ) { \
		return(0);							\
	}									\
	while ( h-- > 0 ) {							\
		const PPC_Word *s = (const PPC_Word *)src;			\
		PPC_Half *d = (PPC_Half *)dst;					\
		int n = info->d_width;						\
										\
		for ( ; (uintptr_t)d & (PPC_LINE - 1); --n ) {			\
			*d++ = (Uint16)pack(*s);				\
			++s;							\
		}								\
		for ( ; n >= 16; n -= 16 ) {					\
			PPC_Word *line = (PPC_Word *)d;				\
			int i;							\
										\
			PPC_NEW_LINE(line);					\
			for ( i = 0; i < 8; i += 2 ) {				\
				const Uint32 p0 = s[0], p1 = s[1], p2 = s[2], p3 = s[3]; \
										\
				line[i] = pack(p0) << 16 | pack(p1);		\
				line[i + 1] = pack(p2) << 16 | pack(p3);	\
				s += 4;						\
			}							\
			d += 16;						\
		}								\
		for ( ; n > 0; --n ) {						\
			*d++ = (Uint16)pack(*s);				\
			++s;							\
		}								\
		src += src_pitch;						\
		dst += dst_pitch;						\
	}									\
	return(1);								\
}

PPC_PACKER(PPC_Pack565, PPC_888_565)
PPC_PACKER(PPC_Pack555, PPC_888_555)

#endif /* WARPUP */
