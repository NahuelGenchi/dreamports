// Functions of the original that Secret Base's twins call and another part's task ports: a stop each, until its twin
// is in, when the stop here goes.
#include "stage_init.h"


/** TaskDestructor_EntityShared, 0x08009670: an enemy gone, its tiles given back, which Neo Green Hill act 1's task
 *  ports. */
void TaskDestructor_EntityShared(struct Task *t) { // dp:stop 0x08009670
}

/** InitScatteringRings, 0x08040ADC: the rings a hurt player drops, which Neo Green Hill act 1's task ports. */
void InitScatteringRings(s32 x, s32 y, s32 rings) { // dp:stop 0x08040ADC
}

/** CreateDustCloud, 0x0801FEA0: the cloud a beaten enemy leaves, which Neo Green Hill act 1's task ports. */
void CreateDustCloud(s16 x, s16 y) { // dp:stop 0x0801FEA0
}

/** CreateTrappedAnimal, 0x08054920: the animal a beaten enemy frees, which Neo Green Hill act 1's task ports. */
void CreateTrappedAnimal(s16 x, s16 y) { // dp:stop 0x08054920
}

/** CreateEnemyDefeatScoreAndManageLives, 0x080095CC: a beaten enemy's score, and the life enough of them give, which
 *  Neo Green Hill act 1's task ports. */
void CreateEnemyDefeatScoreAndManageLives(s16 x, s16 y) { // dp:stop 0x080095CC
}

/** CreateRoomEvent, 0x080182B0: a place for what this console tells the others in a multiplayer game, which the
 *  multiplayer parts' tasks port. */
void *CreateRoomEvent(void) { // dp:stop 0x080182B0
  return 0;
}

