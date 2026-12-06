// A function of the function check's test (../twin.mjs) that takes seven arguments, the fourth a pointer into the
// words of its own stack arguments, in a file of its own so the other tests' calls stay as they are (#2253).
#include "program.h"

/** StackArgs, 0x08001400: reads two signed halfwords from `box` and sums all stack and register arguments into the ball's hits. */
void StackArgs(u32 a, u32 b, u32 c, const s16 *box, u32 d, u32 e, u32 f) {
  u32 sum = a + b + c + d + e + f;
  if (((u32)box & 1) == 0 && (u32)box >= 0x03000000 && (u32)box + 4 <= 0x03008000) {
    gBall.x = box[0];
    gBall.y = box[1];
  }
  gBall.hits = (u16)sum;
}
