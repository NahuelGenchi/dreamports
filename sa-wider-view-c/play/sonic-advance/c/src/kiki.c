// The Kiki: a monkey that climbs up and down its tree, faces the player, and every second time it reaches the top
// stops to throw.
#include "core.h"
#include "stage_objects.h"
#include "task.h"

u32 Coll_Player_Enemy_Attack(struct Sprite *s, s16 x, s16 y);
void TaskDestructor_EntityShared(struct Task *t);

// its sprite and the tiles it takes
#define ANIM_KIKI 401
#define TILES_KIKI 20
// its sprite's animations: climbing, and throwing
#define KIKI_CLIMBING 1
#define KIKI_THROWING 2
// its sprite mirrored across, for facing right, and how far that moves it left
#define KIKI_X_FLIP 0x400
#define KIKI_FACING_RIGHT_SHIFT 8

/** The Kiki's task: its entity and sprite, which way it climbs, a pixel a frame up or down, how far below its place it
 *  is, how many times it has reached the top, and the frames of its throw. */
struct Kiki {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ s8 climb;
  /* 0x3D */ s8 below;
  /* 0x3E */ u8 tops;
  /* 0x3F */ u8 throwFrames;
};

void Task_KikiMain(void);
void sa2__Task_8053A38(void);

/** CreateEntity_Kiki, 0x0801D3AC: the Kiki's task for its entity, climbing down from its place, and its sprite where
 *  it is in the stage. */
void CreateEntity_Kiki(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_KikiMain), sizeof(struct Kiki), 0x2000, 0, CODE(TaskDestructor_EntityShared));
  struct Kiki *kiki = TASK_DATA(t);
  struct Sprite *s = &kiki->s;

  kiki->base.regionX = regionX;
  kiki->base.regionY = regionY;
  kiki->base.me = me;
  kiki->base.meX = me->x;
  kiki->base.id = id;

  kiki->climb = 1;
  kiki->below = 0;
  kiki->tops = 0;
  kiki->throwFrames = 0;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);
  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VramMalloc(TILES_KIKI);
  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_KIKI;
  s->variant = KIKI_CLIMBING;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);
}

/** Task_KikiMain, 0x0801D4CC: the Kiki climbing between the top and the bottom of its stretch of tree. Every second
 *  time it reaches the top it stops to throw. It faces the player, and goes when the player beats it or its sprite is
 *  off the screen. */
void Task_KikiMain(void) {
  struct Kiki *kiki = TASK_DATA(gCurTask);
  struct Sprite *s = &kiki->s;
  struct MapEntity *me = kiki->base.me;
  s16 x, y;

  x = TO_WORLD_POS(kiki->base.meX, kiki->base.regionX);
  y = TO_WORLD_POS(me->y, kiki->base.regionY);

  kiki->below += kiki->climb;
  y += kiki->below;

  s->x = x - gStageCamera.x;
  s->y = y - gStageCamera.y;

  if (kiki->below <= (s8)me->d[1] * 8) {
    kiki->tops++;
    kiki->climb = 1;
    if (!(kiki->tops & 1)) {
      kiki->throwFrames = 0;
      s->variant = KIKI_THROWING;
      gCurTask->main = CODE(sa2__Task_8053A38);
    }
  } else if (kiki->below >= ((s8)me->d[1] * 8 + me->d[3] * 8)) {
    kiki->climb = -1;
  }

  if (Coll_Player_Enemy_Attack(s, x, y)) {
    TaskDestroy(gCurTask);
    return;
  }

  if (IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    SET_MAP_ENTITY_NOT_INITIALIZED(me, kiki->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  if ((gStagePlayer.x >> 8) < x) {
    s->frameFlags &= ~KIKI_X_FLIP;
  } else {
    s->frameFlags |= KIKI_X_FLIP;
    s->x -= KIKI_FACING_RIGHT_SHIFT;
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);
}
