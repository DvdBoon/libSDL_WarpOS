#pragma pack(push,2)
#include <exec/types.h>
#include <exec/libraries.h>
#include <graphics/displayinfo.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <cybergraphx/cybergraphics.h>
#include <proto/graphics.h>
#include <proto/cybergraphics.h>
#pragma pack(pop)

#include "SDL_cgxmodes.h"

#define NO_MODE ((ULONG)INVALID_ID)

__attribute__((section("startup")))
ULONG CGX_ReadModes68k(CGX_ModeJob *job __asm__("a0"))
{
	struct Library *CyberGfxBase = job->CyberGfxBase;
	struct GfxBase *GfxBase = job->GfxBase;
	struct DimensionInfo info;
	struct TagItem tags[4];
	ULONG id, num = 0;
	LONG i;

	for (id = NextDisplayInfo(NO_MODE); id != NO_MODE; id = NextDisplayInfo(id)) {
		DisplayInfoHandle handle;

		if (!IsCyberModeID(id))
			continue;
		handle = FindDisplayInfo(id);
		if (!handle || !GetDisplayInfoData(handle, (UBYTE *)&info, sizeof(info), DTAG_DIMS, 0))
			continue;
		if (num < job->MaxSizes) {
			job->Sizes[num].w = info.Nominal.MaxX + 1;
			job->Sizes[num].h = info.Nominal.MaxY + 1;
		}
		num++;
	}
	job->NumSizes = num;

	for (i = 0; i < CGX_MODE_VISUALS; i++) {
		tags[0].ti_Tag  = CYBRBIDTG_NominalWidth;
		tags[0].ti_Data = 640;
		tags[1].ti_Tag  = CYBRBIDTG_NominalHeight;
		tags[1].ti_Data = 480;
		tags[2].ti_Tag  = CYBRBIDTG_Depth;
		tags[2].ti_Data = job->Visuals[i].Depth;
		tags[3].ti_Tag  = TAG_DONE;
		tags[3].ti_Data = 0;

		id = BestCModeIDTagList(tags);
		job->Visuals[i].ID = id;
		job->Visuals[i].BytesPerPixel = id != NO_MODE ? GetCyberIDAttr(CYBRIDATTR_BPPIX, id) : 0;
	}
	return 1;
}
