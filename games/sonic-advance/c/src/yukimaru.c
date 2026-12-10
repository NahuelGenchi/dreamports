// Yukimaru: a snowman on Ice Mountain that walks to and fro and throws snowballs up at the player, which arc
// up and fall, hurting whoever they touch.
#include "core.h"
#include "sprite.h"
#include "stage_init.h"
#include "task.h"
#include "yukimaru.h"

u32 Coll_Player_Projectile(struct Sprite *s, s16 x, s16 y);

// the snowball's sprite, in the fixed slot its tiles are loaded into
#define SNOWBALL_DEST ((void *)0x06012580)
#define ANIM_SNOWBALL 0x1AB
// how fast the snowball is thrown up, and how much gravity slows it a frame, in 256ths of a pixel a frame
#define SNOWBALL_THROW (-0x500)
#define SNOWBALL_GRAVITY 40
// how far past the screen's sides and top, and below its bottom, a snowball goes before it's gone, in pixels
#define SNOWBALL_MARGIN 20

/** A snowball thrown up: its sprite, where it was thrown from four times over, and how fast it falls. */
struct Snowball {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s16 x4;
  /* 0x32 */ s16 unk32;
  /* 0x34 */ s16 speedY;
  /* 0x36 */ s16 filler36;
};

/** CreateSnowball, 0x08071AE4: a snowball thrown up from a place in the stage, in pixels: its sprite in its
 *  fixed slot in video memory, drawn first with no priority, thrown up at 5 pixels a frame. */
void CreateSnowball(s16 x, s16 y) {
  struct Task *t = TaskCreate(CODE(Task_Snowball), sizeof(struct Snowball), 0x3000, 0, NULL);
  struct Snowball *snowball = TASK_DATA(t);
  struct Sprite *s = &snowball->s;

  s16 x4 = x * 4;

  snowball->speedY = SNOWBALL_THROW;
  snowball->unk32 = 0;
  snowball->x4 = x4;

  s->x = x - 8;
  s->y = y;

  s->graphics.dest = SNOWBALL_DEST;
  s->oamFlags = SPRITE_OAM_ORDER(1);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_SNOWBALL;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->hitboxes[0].index = -1;
  s->frameFlags = 0;

  UpdateSpriteAnimation(s);
}

/** Task_Snowball, 0x08071B94: a snowball thrown up, slowing by gravity a frame, hurting a player it touches.
 *  Its sprite keeps its place in the stage between frames, and is put on the screen only to be drawn. It's gone
 *  once it's well off the screen. */
void Task_Snowball(void) {
  struct Snowball *snowball = TASK_DATA(gCurTask);
  struct Sprite *s = &snowball->s;
  s16 worldX, worldY;

  s->x = snowball->x4 / 4;

  snowball->speedY += SNOWBALL_GRAVITY;
  s->y += snowball->speedY >> 8;

  worldX = s->x;
  worldY = s->y;

  Coll_Player_Projectile(s, worldX, worldY);

  s->x -= gStageCamera.x;
  s->y -= gStageCamera.y;

  if ((u16)(s->x + SNOWBALL_MARGIN) > 276 || s->y + SNOWBALL_MARGIN < 0 || s->y > 240) {
    TaskDestroy(gCurTask);
    return;
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);

  s->x = worldX;
  s->y = worldY;
}
