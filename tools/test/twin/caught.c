// A function of the function check's test (../twin.mjs) that catches a character within a hook's reach while the hook is
// on the screen, in a file of its own so the other tests' calls stay as they are (#2394). Its words are multiplied.c's,
// as one more name in the cartridge would change the calls the other tests get.
#include "program.h"

#define LEFT 50
#define RIGHT 200
#define REACH 16
extern s32 gHold[2];
extern s32 gEdge;

/** Catch, 0x08001680: counts the ball's hits to 57 when the character, whose place is kept in 256ths of a pixel, is
 *  within the hook's reach to its right, while the hook is on the screen: a place for the hook that passes the test
 *  of the character's puts it off the screen, where the function is gone before that test, and only a place for the
 *  character does. */
void Catch(void) {
  s32 hook = gEdge;
  s32 at = gHold[0] >> 8;

  if (hook < LEFT || hook > RIGHT)
    return;
  if (hook <= at && hook + REACH >= at)
    gBall.hits = 57;
}
