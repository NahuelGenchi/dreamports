// Functions of the function check's test (../twin.mjs) that read video memory and write a byte where a pointer leads,
// in a file of their own so the other tests' program stays as it is. On the kit, video memory is the kit's own
// (gba_vram), and a value the check changes there has to reach the twin there. And a byte written through a pointer
// that leads into the palette, video memory or the sprites' list lands as the console lands it, though the twin's C
// writes it as plain memory, as a game's task writes its map entity's (../../gba/twin-bytes.mjs).
#include "program.h"

#ifdef MATCHING
#define VIDEO_READ8(address) (*(volatile u8 *)(address))
#else
#define VIDEO_READ8(address) gba_vram[(address) - TILES]
#endif

/** Look, 0x080005C0: the frame set to a byte of a background tile, as video memory holds it. */
void Look(void) {
  gFrame = VIDEO_READ8(TILES + 8);
}

extern u8 *gMark;

/** Mark, 0x08000700: the frame's lowest byte written where the pointer the program keeps leads. */
void Mark(void) {
  *gMark = gFrame;
}
