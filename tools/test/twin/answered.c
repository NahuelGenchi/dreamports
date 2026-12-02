// Functions of the function check's test (../twin.mjs), one of which acts on what the other gives back, in a file of
// their own so the other tests' calls stay as they are (#2185). The other takes what it judges as arguments, so nothing
// of its own calls is left in memory for the first.
#include "program.h"

extern s16 gSpot;
extern s16 gView;

/** Judge, 0x08001300: 1 for a spot from 1,000 to 1,007 and the one view that fits it, moved up five bits and turned round
 *  where the spot has bits set with some always set, and 0 for anything else. */
u32 Judge(s32 spot, s32 view) {
  if (spot < 1000) return 0;
  if (spot > 1007) return 0;
  if (((view << 5) ^ (spot | 0x1235)) != 0x1447D) return 0;
  return 1;
}

/** Ask, 0x08001280: counts the ball's hits to 49 when Judge gives 1 of the spot and the view. */
void Ask(void) {
  if (Judge(gSpot, gView)) gBall.hits = 49;
}
