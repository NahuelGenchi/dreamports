// A function of the function check's test (../twin.mjs) that reads a number far into a list one of the game's own tables
// in the cartridge points to, in a file of its own so the other tests' program stays as it is. Which number it reads
// comes from another of the table's lists, so a table made up whole, with lists of a few numbers each, reads nothing
// of what was made up there, and only the table as the cartridge has it, with the stretch of one list the call read
// moved to the work memory and made up, takes the function's last path (../../gba/twin-shapes.mjs, #2521).
#include "program.h"

/** A level: each place's tile, and each tile's height and slope. */
struct Level {
  const u16 *tiles;
  const u8 *heights;
  const u8 *slopes;
};

extern const struct Level *gLevel;
extern u16 gPlace;
extern u32 gSlid;
extern u16 gFar;

/** Slide, 0x08001900: adds 1 for a tile of height 5, and 2 instead when its slope is 0xB0, which no tile's is, or 4
 *  when gFar is 321 as well, which needs a value of the memory's changed beside the number made up (#2534). */
void Slide(void) {
  u32 tile = gLevel->tiles[gPlace & 7];
  if (gLevel->heights[tile] == 5) {
    if (gLevel->slopes[tile] == 0xB0) {
      if (gFar == 321) gSlid += 4;
      else gSlid += 2;
    } else gSlid += 1;
  }
}
