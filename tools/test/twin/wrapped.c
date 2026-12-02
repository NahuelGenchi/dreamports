// A function of the function check's test (../twin.mjs) with a way only a place that wraps round takes, in a file of its
// own so the other tests' calls stay as they are (#2180).
#include "program.h"

extern s16 gSpot;
extern s16 gView;

/** Wrap, 0x08001180: the ball's count of hits to 45 when a place is out of a view's range, the two compared in 32 bits,
 *  and still from 100 to 107 past the view in 16, as a place on the screen is kept: only with each near an end of what a
 *  halfword holds, where their difference wraps round, as an object's place and the camera's do. */
void Wrap(void) {
  s16 seen = gSpot - gView;

  if ((gSpot > gView + 288 || gSpot < gView - 128) && seen >= 100 && seen < 108) gBall.hits = 45;
}
