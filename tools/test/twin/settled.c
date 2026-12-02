// A function of the function check's test (../twin.mjs) that tests the same place twice, and acts on it the first
// time, with a store through a pointer it reads between, in a file of its own so the other tests' program stays as it
// is (#2170). Its inner way the second time needs that store to change the place: the thing's data is where the hold
// is, so the store adds 16 to the thing the hold is on. A call that starts with the hold on the thing is undone by
// the first test, so the check has to move the store onto the hold, and then aim what it stores through the store.
#include "program.h"

/** What holds a thing, and the thing it holds. */
struct Hold {
  u32 flags;
  void *on;
};

/** A thing, kept in the work memory where gSlot says. */
struct Thing {
  s32 kind;
  s32 size;
  s32 moved;
};

extern volatile struct Hold gHold;
extern u16 gSlot;

/** Settle, 0x08001000: lets go of the thing gSlot says when the hold is on it with its flag set, moves the thing on 16,
 *  and lets go of it again if the hold is on it then, the ball's count of hits to 77. */
void Settle(void) {
  struct Thing *thing = (struct Thing *)(0x03000000 + gSlot);

  if ((gHold.flags & 8) && gHold.on == thing) {
    gHold.on = 0;
    gHold.flags &= ~8;
  }
  thing->moved += 16;
  if ((gHold.flags & 8) && gHold.on == thing) {
    gHold.on = 0;
    gHold.flags &= ~8;
    gBall.hits = 77;
  }
}
