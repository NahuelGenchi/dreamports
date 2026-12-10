// A boss's sprite meeting a character, declared for the bosses that call them.
#ifndef BOSS_COLLISION_H
#define BOSS_COLLISION_H
#include "console.h"

struct Sprite;
struct StagePlayer;

u32 Coll_Player_Boss(struct Sprite *s, s16 sx, s16 sy, struct StagePlayer *p);
u32 sub_800BF10(struct Sprite *s, s16 sx, s16 sy, struct StagePlayer *p);

#endif
