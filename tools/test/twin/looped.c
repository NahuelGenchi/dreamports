// A function of the function check's test (../twin.mjs) that goes round a loop once for each of two characters, in a
// file of its own so the other tests' calls stay as they are (#2399). Its words are the byte and the hold of settled.c,
// as one more name in the cartridge would change the calls the other tests get.
#include "program.h"

#define ON_ROPE 9
#define AT 77
extern u8 gNear;
extern s32 gHold[2];

/** Ride, 0x08001700: for each of the two characters, whose four bits of the byte say what they hold, 9 for the rope,
 *  and whose place is kept in 256ths of a pixel, counts the ball's hits to 59 when the second is on the rope at 77, and
 *  to 60 when the first is. The test of which character's turn it is compares only the loop's own count, which no
 *  value read sets, so only the second pass takes its other way, and that pass gets there only with its own four bits
 *  and its own place just so. */
void Ride(void) {
  s32 i;

  for (i = 0; i < 2; i++) {
    if (((gNear >> (i * 4)) & 0xF) != ON_ROPE)
      continue;
    if ((gHold[i] >> 8) != AT)
      continue;
    if (i != 0)
      gBall.hits = 59;
    else
      gBall.hits = 60;
  }
}
