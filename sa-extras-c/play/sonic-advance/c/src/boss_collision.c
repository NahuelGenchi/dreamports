// A boss's sprite meeting a character: one the character's attack can hit, and one that only hurts.
#include "core.h"
#include "sprite.h"
#include "stage_init.h"
#include "boss_collision.h"

// the player's state: dead
#define MOVESTATE_DEAD 0x80
// Amy, among the characters
#define CHARACTER_AMY 3
// what came of a meeting: nothing, the character's attack hit the boss, or the boss hurt the character
#define HIT_NONE 0
#define HIT_ENEMY 1
#define HIT_PLAYER 2

// a box's sides from where its sprite is
#define BOX_LEFT(x, box) ((x) + (box).left)
#define BOX_RIGHT(x, box) (BOX_LEFT(x, box) + ((box).right - (box).left))
#define BOX_TOP(y, box) ((y) + (box).top)
#define BOX_BOTTOM(y, box) (BOX_TOP(y, box) + ((box).bottom - (box).top))
// whether two boxes touch: across, then down, each with either one first
#define BOXES_TOUCH(x0, y0, b0, x1, y1, b1)                                                          \
  (((BOX_LEFT(x0, b0) <= BOX_LEFT(x1, b1) && BOX_RIGHT(x0, b0) >= BOX_LEFT(x1, b1))                  \
    || (BOX_LEFT(x0, b0) >= BOX_LEFT(x1, b1) && BOX_RIGHT(x1, b1) >= BOX_LEFT(x0, b0)))              \
   && ((BOX_TOP(y0, b0) <= BOX_TOP(y1, b1) && BOX_BOTTOM(y0, b0) >= BOX_TOP(y1, b1))                 \
       || (BOX_TOP(y0, b0) >= BOX_TOP(y1, b1) && BOX_BOTTOM(y1, b1) >= BOX_TOP(y0, b0))))

u32 Coll_DamagePlayer(struct StagePlayer *p);

/** Coll_Player_Boss, 0x0800B8B4: a boss's sprite at a place meeting one character alive, and what came of it: 1 when
 *  the character's attack box hit its box, which sends them back the way they came, Amy at half her speed across, 2
 *  when its box hurt the character's body, and 0 for nothing. */
u32 Coll_Player_Boss(struct Sprite *s, s16 sx, s16 sy, struct StagePlayer *p) {
  struct PlayerSpriteInfo *psi = p->bodySprite;
  struct PlayerSprite2 *sprPlayer = &psi->s;

  if (s->hitboxes[0].index != -1) {
    if (!(p->moveState & MOVESTATE_DEAD)) {
      if (sprPlayer->hitboxes[1].index != -1
          && BOXES_TOUCH(sx, sy, s->hitboxes[0], p->x >> 8, p->y >> 8, sprPlayer->hitboxes[1])) {
        if (p->character != CHARACTER_AMY) {
          p->speedAirX = -p->speedAirX;
          p->speedAirY = -p->speedAirY;
        } else {
          p->speedAirX >>= 1;
          p->speedAirY = -p->speedAirY;
        }

        return HIT_ENEMY;
      }

      if (sprPlayer->hitboxes[0].index != -1) {
        if (BOXES_TOUCH(sx, sy, s->hitboxes[0], p->x >> 8, p->y >> 8, sprPlayer->hitboxes[0])) {
          Coll_DamagePlayer(p);
          return HIT_PLAYER;
        }
      }
    }
  }

  return HIT_NONE;
}

/** sub_800BF10, 0x0800BF10: a boss's sprite at a place meeting one character alive, which no attack can hit: 2 when
 *  its box hurt the character's body, and 0 for nothing. */
u32 sub_800BF10(struct Sprite *s, s16 sx, s16 sy, struct StagePlayer *p) {
  struct PlayerSpriteInfo *psi = p->bodySprite;
  struct PlayerSprite2 *sprPlayer = &psi->s;

  if (s->hitboxes[0].index != -1 && !(p->moveState & MOVESTATE_DEAD) && sprPlayer->hitboxes[0].index != -1) {
    if (BOXES_TOUCH(sx, sy, s->hitboxes[0], p->x >> 8, p->y >> 8, sprPlayer->hitboxes[0])) {
      Coll_DamagePlayer(p);

      return HIT_PLAYER;
    }
  }

  return HIT_NONE;
}
