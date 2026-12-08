// A function of the function check's test (../twin.mjs) that tests whether a little added to a total takes it past a
// step, by two divisions through the BIOS, in a file of its own so the other tests' calls stay as they are (#2385). Its
// word is the total of through.c, as one more name in the cartridge would change the calls the other tests get.
#include "program.h"

#ifdef MATCHING
s32 Div(s32 num, s32 denom);
#else
// what the BIOS works out for a game's swi 6, as bios.c has it: the quotient, rounded toward zero
static s32 Div(s32 num, s32 denom) { return num / denom; }
#endif
extern u32 gTotal;

/** Step, 0x08001600: adds 1 to the total, which runs 7 behind what it counts, and counts the ball's hits to 53 when that
 *  takes what it counts past a multiple of 50,000: only a total 8 under one does, which is no number the function
 *  meets, and nothing it compares is the total itself. */
void Step(void) {
  s32 was = gTotal;

  gTotal = was + 1;
  if (Div(was + 8, 50000) != Div(was + 7, 50000)) gBall.hits = 53;
}
