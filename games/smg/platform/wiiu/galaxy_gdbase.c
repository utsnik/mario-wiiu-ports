/* GD display-list base for the Galaxy Wii U port (replaces decomp dolphin/src/gd/GDBase.c in this target).
 *
 * The SDK's GDPadCurr32 pads by the ABSOLUTE address of the write pointer. That equals "pad the list to a
 * 32-byte multiple" only when the list buffer starts 32-byte aligned. Galaxy builds its lists in stack buffers
 * declared ATTRIBUTE_ALIGN(32), and under GCC the RVL types.h defines ATTRIBUTE_ALIGN as nothing, so those
 * buffers are only 8/16-aligned. On the console MarioActor::createRainbowDL then measured 10 command bytes as
 * a 40-byte list and copied 64 bytes into a 32-byte DLchanger buffer: a heap overrun, and a list that ends in
 * heap-header bytes (opcode 0x15 every draw, 18-24 fps with the launch-star trail; Cemu's stacks happened to
 * be aligned). Padding relative to the list start gives the SDK result for aligned buffers and the intended
 * result for the others.
 */
#include <dolphin/gd/GDBase.h>
#include <dolphin/os.h>

GDLObj* __GDCurrentDL = NULL;
static GDOverflowCb s_overflowCb = NULL;

void GDInitGDLObj(GDLObj* dl, void* start, u32 length)
{
	dl->start  = start;
	dl->ptr    = start;
	dl->top    = (u8*)start + length;
	dl->length = length;
}

void GDFlushCurrToMem(void)
{
	DCFlushRange(__GDCurrentDL->start, __GDCurrentDL->length);
}

void GDPadCurr32(void)
{
	u32 used = (u32)(__GDCurrentDL->ptr - __GDCurrentDL->start);
	while (used & 0x1f) {
		__GDWrite(0);
		used++;
	}
}

void GDOverflowed(void)
{
	if (s_overflowCb != NULL) {
		s_overflowCb();
	}
}

void GDSetOverflowCallback(GDOverflowCb callback) { s_overflowCb = callback; }

GDOverflowCb GDGetOverflowCallback(void) { return s_overflowCb; }
