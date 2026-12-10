// The breakable wall: a wall that pushes a character out of its sides until they touch it with their attack
// out, when it breaks with a crumbling sound and its tiles fall away.
#include "core.h"
#include "breakable_wall.h"
#include "sprite.h"
#include "stage_objects.h"
#include "task.h"

// its tiles, in 8 by 8 blocks
#define TILES_BREAKABLE_WALL 32
// a sprite turned to face left
#define SPRITE_X_FLIP 0x400

void VramFree(void *addr);

/** The wall's task: its entity and its sprite, the frames since it broke, and how far across its falling tiles
 *  drift. The original asks for 68 bytes for it. */
struct BreakableWall {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ s16 timer;
  /* 0x3E */ s16 speedX;
};
#define BREAKABLE_WALL_SIZE 68

// each level's breakable wall sprite
extern const u16 gUnknown_080B854C[];

/** CreateEntity_BreakableWall, 0x08027940: the wall's task for its entity, and its sprite, the zone's own, turned
 *  to face left when the entity's first number isn't 0. Its place is set from the entity's `x` already taken, as
 *  the original does, and set again each frame. */
void CreateEntity_BreakableWall(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_BreakableWall), BREAKABLE_WALL_SIZE, 0x2000, 0,
                              CODE(TaskDestructor_BreakableWall));
  struct BreakableWall *wall = TASK_DATA(t);
  struct Sprite *s = &wall->s;

  wall->base.regionX = regionX;
  wall->base.regionY = regionY;
  wall->base.me = me;
  wall->base.meX = me->x;
  wall->base.id = id;
  SET_MAP_ENTITY_INITIALIZED(me);

  wall->timer = 0;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);
  s->graphics.dest = VramMalloc(TILES_BREAKABLE_WALL);

  s->graphics.anim = gUnknown_080B854C[gCurrentLevel];
  s->variant = 0;
  s->oamFlags = SPRITE_OAM_ORDER(15);
  s->graphics.size = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);

  if ((s8)me->d[0] != 0) {
    s->frameFlags |= SPRITE_X_FLIP;
  }

  UpdateSpriteAnimation(s);
}

/** TaskDestructor_BreakableWall, 0x08027FF0: the wall gone, its tiles given back. */
void TaskDestructor_BreakableWall(struct Task *t) {
  struct BreakableWall *wall = TASK_DATA(t);
  VramFree(wall->s.graphics.dest);
}
