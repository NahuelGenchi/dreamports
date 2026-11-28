// Functions of the original that Secret Base's twins call and another part's task ports: a stop each, until its twin
// is in, when the stop here goes.
#include "stage_init.h"

/** Coll_DamagePlayer, 0x0800C558: a character hurt, which Neo Green Hill act 2's task ports. */
void Coll_DamagePlayer(struct StagePlayer *p) { // dp:stop 0x0800C558
}

/** TaskDestructor_EntityShared, 0x08009670: an enemy gone, its tiles given back, which Neo Green Hill act 1's task
 *  ports. */
void TaskDestructor_EntityShared(struct Task *t) { // dp:stop 0x08009670
}

/** Coll_Player_Projectile, 0x0800B798: a shot hitting a character, which Neo Green Hill act 1's task ports. */
void Coll_Player_Projectile(struct Sprite *s, s32 x, s32 y) { // dp:stop 0x0800B798
}
