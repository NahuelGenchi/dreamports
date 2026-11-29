// Secret Base's swinging hook: a hook on an arm that swings from its anchor, which a character grabs and lets go of
// with a jump.
#include "core.h"
#include "sprite.h"
#include "stage_objects.h"
#include "task.h"

// its hook, which the hook rail's sprite has too, and its anchor's two pieces, and the tiles each takes
#define ANIM_HOOK 504
#define ANIM_ANCHOR_HANDLES 503
#define TILES_HOOK 16
#define TILES_ANCHOR_PIECE 1
// a sprite turned, at twice its size, by one of the console's matrices
#define SPRITE_ROTATED(matrix) ((matrix) | 0x20 | 0x40)

/** How a sprite is turned and scaled, and where. */
struct HookTransform {
  /* 0x00 */ s16 rotation;
  /* 0x02 */ s16 qScaleX;
  /* 0x04 */ s16 qScaleY;
  /* 0x06 */ s16 x;
  /* 0x08 */ s16 y;
};

/** The hook's task: its entity, its hook and its anchor's two pieces, how the hook is turned, how fast it swings and
 *  how far it has, what each character does with it, its angle, and a number of its own. */
struct SwingingHook {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s1;
  /* 0x3C */ struct Sprite s2;
  /* 0x6C */ struct Sprite s3;
  /* 0x9C */ struct HookTransform transform;
  /* 0xA8 */ s32 qUnkA8;
  /* 0xAC */ s32 qUnkAC;
  /* 0xB0 */ u8 unkB0[2];
  /* 0xB2 */ u16 unkB2;
  /* 0xB4 */ u8 unkB4;
};

extern u8 gOamMatrixIndex;   // counted up by each sprite that takes a priority from it

void Task_SwingingHook(void);
void sub_8088368(struct Task *t);   // TaskDestructor_SwingingHook, in secret_base_objects.c

/** CreateEntity_SwingingHook, 0x08087394: the hook's task for its entity on the map, still, starting a quarter turn
 *  round when its entity's first number isn't 0, with its hook turned by a matrix of its own and its anchor's two
 *  pieces where it is on the screen. */
void CreateEntity_SwingingHook(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_SwingingHook), sizeof(struct SwingingHook), 0x2000, 0, CODE(sub_8088368));
  struct SwingingHook *hook = TASK_DATA(t);
  struct Sprite *s1 = &hook->s1;
  struct Sprite *s2 = &hook->s2;
  struct Sprite *s3 = &hook->s3;
  struct HookTransform *tf = &hook->transform;
  s16 worldX, worldY;

  hook->base.regionX = regionX;
  hook->base.regionY = regionY;
  hook->base.me = me;
  hook->base.meX = me->x;
  hook->base.id = id;

  hook->unkB4 = 0;
  hook->qUnkA8 = 0;
  hook->qUnkAC = 0;
  hook->unkB0[0] = 0;
  hook->unkB0[1] = 0;

  if ((s8)me->d[0] != 0) {
    hook->unkB2 = 0x100;
  } else {
    hook->unkB2 = 0;
  }

  {
    s1->x = TO_WORLD_POS(me->x, regionX) - gStageCamera.x;
    s1->y = TO_WORLD_POS(me->y, regionY) - gStageCamera.y;
    me->x = -2;

    s1->graphics.dest = VramMalloc(TILES_HOOK);
    s1->oamFlags = SPRITE_OAM_ORDER(18);
    s1->graphics.size = 0;
    s1->graphics.anim = ANIM_HOOK;
    s1->variant = 1;
    s1->animCursor = 0;
    s1->qAnimDelay = 0;
    s1->prevVariant = 0xFF;
    s1->animSpeed = SPRITE_ANIM_SPEED_1;
    s1->palId = 0;
    s1->hitboxes[0].index = -1;

    if (((s8 *)me->d)[0]) {
      s1->frameFlags = SPRITE_PRIORITY(gOamMatrixIndex++) | SPRITE_ROTATED(30);
    } else {
      s1->frameFlags = SPRITE_PRIORITY(gOamMatrixIndex++) | SPRITE_ROTATED(31);
    }
  }

  {
    s3->x = TO_WORLD_POS(me->x, regionX) - gStageCamera.x;
    s3->y = TO_WORLD_POS(me->y, regionY) - gStageCamera.y - 8;

    s3->graphics.dest = VramMalloc(TILES_ANCHOR_PIECE);
    s3->oamFlags = SPRITE_OAM_ORDER(18);
    s3->graphics.size = 0;
    s3->graphics.anim = ANIM_ANCHOR_HANDLES;
    s3->variant = 2;
    s3->animCursor = 0;
    s3->qAnimDelay = 0;
    s3->prevVariant = 0xFF;
    s3->animSpeed = SPRITE_ANIM_SPEED_1;
    s3->palId = 0;
    s3->hitboxes[0].index = -1;
    s3->frameFlags = SPRITE_PRIORITY(2);
  }

  {
    s2->x = TO_WORLD_POS(me->x, regionX) - gStageCamera.x;
    s2->y = TO_WORLD_POS(me->y, regionY) - gStageCamera.y;

    s2->graphics.dest = VramMalloc(TILES_ANCHOR_PIECE);
    s2->oamFlags = SPRITE_OAM_ORDER(18);
    s2->graphics.size = 0;
    s2->graphics.anim = ANIM_ANCHOR_HANDLES;
    s2->variant = 1;
    s2->animCursor = 0;
    s2->qAnimDelay = 0;
    s2->prevVariant = 0xFF;
    s2->animSpeed = SPRITE_ANIM_SPEED_1;
    s2->palId = 0;
    s2->hitboxes[0].index = -1;
    s2->frameFlags = SPRITE_PRIORITY(2);
  }

  worldX = TO_WORLD_POS(hook->base.meX, hook->base.regionX);
  worldY = TO_WORLD_POS(me->y, hook->base.regionY);

  tf->rotation = 0;
  tf->qScaleX = 0x100;
  tf->qScaleY = 0x100;
  tf->x = worldX - gStageCamera.x;
  tf->y = worldY - gStageCamera.y;

  UpdateSpriteAnimation(s3);
  UpdateSpriteAnimation(s2);
}
