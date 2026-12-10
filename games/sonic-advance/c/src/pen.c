// Pen: a penguin on Ice Mountain that walks to and fro and slides snowballs along the floor at the player,
// which break into pieces when they land hard, hit, or reach a steep slope.
#include "core.h"
#include "sprite.h"
#include "stage_init.h"
#include "task.h"
#include "pen.h"

u32 Coll_Player_Projectile(struct Sprite *s, s16 x, s16 y);
s32 EntitySensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation,
                     s32 (*func)(s32 pos, s32 other, u32 layer, u8 *outRotation));
s32 Div(s32 num, s32 denom);
extern const s16 gSineTable[];

// the snowball's sprite, in the fixed slot its tiles are loaded into
#define SNOWBALL_DEST ((void *)0x060125A0)
#define ANIM_PEN_SNOWBALL 428
// how fast Pen slides its snowball, in 256ths of a pixel a frame, and how long it lasts
#define PEN_SNOWBALL_SPEED 512
#define PEN_SNOWBALL_LIFE 800
// falling, anything faster than this when it lands breaks the snowball, in 256ths of a pixel a frame
#define PEN_SNOWBALL_LANDS_HARD 0x400

/** A snowball Pen slides along the floor: its sprite, how fast across and down it goes, where it is against
 *  where it started in 256ths of a pixel, where it started, how long it lasts, the floor's angle and whether
 *  it is off the floor. */
struct PenSnowball {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s16 velX;
  /* 0x32 */ s16 velY;
  /* 0x34 */ s32 qX;
  /* 0x38 */ s32 qY;
  /* 0x3C */ s32 originX;
  /* 0x40 */ s32 unk40;
  /* 0x44 */ s32 originY;
  /* 0x48 */ u16 life;
  /* 0x4A */ u8 angle;
  /* 0x4B */ u8 air;
};

/** CreatePenMk1Snowball, 0x08073B9C: a snowball Pen slides along the floor from a place in the stage, in
 *  pixels, to the right when `right` isn't 0: its sprite in its fixed slot in video memory, drawn ninth with
 *  priority 2, at first kept on the floor it starts on. */
void CreatePenMk1Snowball(s16 x, s16 y, u8 right) {
  struct Task *t = TaskCreate(CODE(Task_PenMk1Snowball), sizeof(struct PenSnowball), 0x3000, 0, NULL);
  struct PenSnowball *snowball = TASK_DATA(t);
  struct Sprite *s = &snowball->s;
  u8 rotation;

  snowball->angle = 0;
  snowball->velX = right != 0 ? PEN_SNOWBALL_SPEED : -PEN_SNOWBALL_SPEED;
  snowball->velY = 0;
  snowball->qX = 0;
  snowball->qY = 0;
  snowball->originX = x;
  snowball->originY = y;
  snowball->air = 0;
  snowball->life = PEN_SNOWBALL_LIFE;
  snowball->qY += EntitySensorCast(y, x, 1, 8, &rotation, CODE(GetTileHeightAndRotation));

  s->x = x;
  s->y = y;

  s->graphics.dest = SNOWBALL_DEST;
  s->oamFlags = SPRITE_OAM_ORDER(9);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_PEN_SNOWBALL;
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

// the pieces' sprite, in the fixed slot its tiles are loaded into
#define PIECES_DEST ((void *)0x06012620)
#define ANIM_PEN_SNOWBALL_PIECES 429
// how fast a piece is thrown up, and how much gravity slows it a frame, in 256ths of a pixel a frame
#define PIECES_THROW_UP (-960)
#define PIECES_GRAVITY 60

/** The pieces a snowball breaks into: its sprite, how fast up it was thrown, where the two pieces are in
 *  256ths of a pixel, and the floor distance it started with, kept but never used. */
struct PenSnowballPieces {
  /* 0x00 */ struct Sprite s;
  /* 0x30 */ s16 velX;
  /* 0x32 */ s16 velY;
  /* 0x34 */ s32 unk34;
  /* 0x38 */ s32 unk38;
  /* 0x3C */ s32 qLeft;
  /* 0x40 */ s32 qRight;
  /* 0x44 */ s32 qY;
  /* 0x48 */ u8 filler48[3];
  /* 0x4B */ u8 unk4B;
};

/** CreatePenMk1SnowballDebris, 0x08073EF0: the two pieces a snowball breaks into at a place in the stage, in
 *  pixels: thrown up at 3.75 pixels a frame, one moving a pixel a frame left and the other as far right, their
 *  sprite in its fixed slot in video memory, drawn ninth with priority 2. */
void CreatePenMk1SnowballDebris(s16 x, s16 y) {
  struct Task *t = TaskCreate(CODE(Task_SnowballDebris), sizeof(struct PenSnowballPieces), 0x3000, 0, NULL);
  struct PenSnowballPieces *pieces = TASK_DATA(t);
  struct Sprite *s = &pieces->s;

  pieces->velX = -256;
  pieces->velY = PIECES_THROW_UP;
  pieces->unk34 = 0;
  pieces->unk38 = 0;
  pieces->qLeft = x << 8;
  pieces->qRight = x << 8;
  pieces->qY = y << 8;
  pieces->unk4B = 0;
  pieces->unk38 += EntitySensorCast(y, x, 1, 8, NULL, CODE(GetTileHeightAndRotation));

  s->x = x;
  s->y = y;

  s->graphics.dest = PIECES_DEST;
  s->oamFlags = SPRITE_OAM_ORDER(9);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_PEN_SNOWBALL_PIECES;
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

/** Task_SnowballDebris, 0x08073FE8: the pieces of a broken snowball, falling and spreading a pixel a frame
 *  either way, drawn the same way round twice. Gone once well below the screen. */
void Task_SnowballDebris(void) {
  struct PenSnowballPieces *pieces = TASK_DATA(gCurTask);
  struct Sprite *s = &pieces->s;

  pieces->qLeft += pieces->velX;
  pieces->qRight -= pieces->velX;
  s->x = pieces->qLeft >> 8;
  pieces->velY += PIECES_GRAVITY;
  pieces->qY += pieces->velY;
  s->y = pieces->qY >> 8;

  s->x -= gStageCamera.x;
  s->y -= gStageCamera.y;

  if (s->y > 240) {
    TaskDestroy(gCurTask);
    return;
  }

  UpdateSpriteAnimation(s);
  DisplaySprite(s);
  s->x = (pieces->qRight >> 8) - gStageCamera.x;
  DisplaySprite(s);
}
