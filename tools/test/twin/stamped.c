// A function of the function check's test (../twin.mjs) that tests a value with bits set in it, in a file of its own so
// the other tests' calls stay as they are (#2183). Its two words are the hold's of settled.c, as one more name in the
// cartridge would change the calls the other tests get.
#include "program.h"

extern u32 gHold[2];

/** Stamp, 0x08001200: a word moved up four bits, with two set, then turned round where another word says, and cleared
 *  where it has bits 4 to 7 set. Counts the ball's hits to 47 when what's left is one number: the word that gives it
 *  depends on the other word, so no number in the code is it, nor one as far from it as the sum is. */
void Stamp(void) {
  u32 stamped = ((gHold[0] << 4) | 3) ^ (gHold[1] | 0x01234567);

  stamped &= ~(gHold[1] & 0xF0);
  if (stamped == 0x5A3C1E04) gBall.hits = 47;
}
