// The Tentou, Secret Base's ladybird: it walks along its stretch and, near the player, throws two shots that arc down.
#include "core.h"
#include "stage_objects.h"
#include "task.h"

void Coll_Player_Projectile(struct Sprite *s, s32 x, s32 y);
void TaskDestructor_EntityShared(struct Task *t);

// its sprite and its shots', and the tiles each takes
#define ANIM_TENTOU 412
#define ANIM_TENTOU_SHOT 410
#define TILES_TENTOU 6
#define TILES_TENTOU_SHOT 4

/** A shot: its sprite, where it is across, in quarter pixels, how fast it goes, and how fast it falls. */
struct TentouShot {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s32 x;
  /* 0x34 */ s32 speedX;
  /* 0x38 */ s16 speedY;
};

/** The Tentou's task: its entity and sprite, how fast it walks and how far it has, and how it turns and throws. */
struct Tentou {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ s32 qSpeed;
  /* 0x40 */ s32 qWalked;
  /* 0x44 */ s16 unk44;
  /* 0x46 */ s16 unk46;
  /* 0x48 */ s32 flags;
  /* 0x4C */ u8 unk4C;
  /* 0x4E */ u16 unk4E;
  /* 0x50 */ s32 unk50;
  /* 0x54 */ s32 unk54;
  /* 0x58 */ s16 unk58;
  /* 0x5A */ s16 unk5A;
};

void Task_TentouMain(void);
void sub_8074C50(void);
void sub_8074CE8(struct Task *t);   // TaskDestructor_TentouProjectiles, in secret_base_objects.c

/** CreateEntity_Tentou, 0x0807406C: the Tentou's task for its entity, walking left at five eighths of a pixel a
 *  frame, or right when the player is already past it, and its sprite where it is in the stage. */
void CreateEntity_Tentou(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t = TaskCreate(CODE(Task_TentouMain), sizeof(struct Tentou), 0x2000, 0, CODE(TaskDestructor_EntityShared));
  struct Tentou *tentou = TASK_DATA(t);
  struct Sprite *s = &tentou->s;

  tentou->base.regionX = regionX;
  tentou->base.regionY = regionY;
  tentou->base.me = me;
  tentou->base.meX = me->x;
  tentou->base.id = id;

  tentou->qSpeed = -0xA0;
  tentou->qWalked = 0;
  tentou->unk44 = 0;
  tentou->unk46 = 0;
  tentou->flags = 0;
  tentou->unk4C = (s8)me->d[1];
  tentou->unk50 = 0;
  tentou->unk54 = 0;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);

  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VramMalloc(TILES_TENTOU);
  s->graphics.anim = ANIM_TENTOU;
  s->variant = 0;
  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);

  if ((gStagePlayer.x >> 8) >= TO_WORLD_POS(tentou->base.meX, tentou->base.regionX)) {
    tentou->qSpeed = 0xA0;
    tentou->flags |= 0x400;
  }

  if ((s8)me->d[0] >= 0) {
    tentou->unk58 = 8;
    tentou->unk4E = 0;
    tentou->unk5A = 0;
  } else {
    tentou->unk58 = 8;
    tentou->unk4E = 0x40;
    tentou->unk5A = 0;
  }

  // the original sets these again whichever way it went
  tentou->unk5A = 8;
  tentou->unk4E = 0;

  UpdateSpriteAnimation(s);
}

/** Task_TentouMain, 0x08074218: the Tentou walking, not ported yet. */
void Task_TentouMain(void) { // dp:stop 0x08074218
}

/** CreateTentouProjectiles, 0x08074888: the Tentou's two shots at a place, 8 pixels to each side, going out at six
 *  quarters of a pixel a frame. */
void CreateTentouProjectiles(s16 screenX, s16 screenY) {
  struct TentouShot *shot;
  struct Task *t;
  struct Sprite *s;
  s32 i;

  for (i = 0; i < 2; i++) {
    t = TaskCreate(CODE(sub_8074C50), sizeof(struct TentouShot), 0x3000, 0, CODE(sub_8074CE8));
    shot = TASK_DATA(t);
    s = &shot->s;

    shot->x = screenX * 4;
    shot->speedY = 0;
    shot->speedX = 6;

    if (i != 0) {
      s32 back = -shot->speedX;
      shot->speedX = back;
      shot->x = (screenX - 6) * 4;
      s->x = screenX - 8;
    } else {
      shot->x = (screenX + 6) * 4;
      s->x = screenX + 8;
    }

    s->y = screenY;

    s->graphics.dest = VramMalloc(TILES_TENTOU_SHOT);
    s->oamFlags = SPRITE_OAM_ORDER(9);
    s->graphics.size = 0;
    s->graphics.anim = ANIM_TENTOU_SHOT;
    s->variant = 0;
    s->animCursor = 0;
    s->qAnimDelay = 0;
    s->prevVariant = 0xFF;
    s->animSpeed = SPRITE_ANIM_SPEED_1;
    s->palId = 0;
    s->hitboxes[0].index = -1;
    s->frameFlags = SPRITE_PRIORITY(2);

    UpdateSpriteAnimation(s);
  }
}

/** sub_8074C50, 0x08074958: a shot a frame on, across by its speed and falling faster by 40 256ths of a pixel each
 *  frame, hitting the player, drawn where the camera sees it, and gone once it's off the screen. */
void sub_8074C50(void) {
  struct TentouShot *shot = TASK_DATA(gCurTask);
  struct Sprite *s = &shot->s;
  s32 worldX, worldY;
  s32 x;

  shot->x += shot->speedX;
  x = shot->x;
  s->x = x >> 2;

  shot->speedY += 40;
  s->y += shot->speedY >> 8;
  worldX = s->x;
  worldY = s->y;

  Coll_Player_Projectile(&shot->s, worldX, worldY);

  shot->s.x -= gStageCamera.x;
  shot->s.y -= gStageCamera.y;

  if ((u16)(s->x + 20) > 240 + 36 || s->y + 20 < 0 || s->y > 160 + 80) {
    TaskDestroy(gCurTask);
    return;
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);

  s->x = worldX;
  s->y = worldY;
}
