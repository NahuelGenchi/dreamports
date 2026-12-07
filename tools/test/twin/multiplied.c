// A function of the function check's test (../twin.mjs) that tests a value worked out by multiplying values read from
// memory, in a file of its own so the other tests' calls stay as they are (#2379). Its words are the hold's of
// settled.c and the edge of chain.c, as one more name in the cartridge would change the calls the other tests get.
#include "program.h"

extern s32 gHold[2];
extern s32 gEdge;

/** Slope, 0x08001580: a height turned round, times a slope and a speed, kept in 65536ths, less 42. Counts the ball's
 *  hits to 51 when that comes out at -0x800 in whole steps: only a product within a step of it does, and no number in
 *  the code is one of its three factors. */
void Slope(void) {
  s32 slid = ((-gHold[0] * gHold[1]) * gEdge >> 16) - 42;

  if (slid == -0x800) gBall.hits = 51;
}
