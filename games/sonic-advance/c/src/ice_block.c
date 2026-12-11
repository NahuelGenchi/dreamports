// Ice Mountain's block of ice: solid like a boulder until it breaks, when four shards spin out and fall.
#include "core.h"
#include "stage_objects.h"
#include "task.h"
#include "ice_block.h"

void VramFree(void *addr);
void sa2__sub_8004E14(struct Sprite *s, struct PieceTransform *transform);

extern u8 gOamMatrixIndex;   // the next of the console's matrices a turned sprite takes

// the shards' two kinds, small and large, and the tiles each takes
#define ANIM_ICE_SHARDS_SMALL 0x22D
#define TILES_ICE_SHARDS_SMALL 4
#define ANIM_ICE_SHARDS_LARGE 0x22C
#define TILES_ICE_SHARDS_LARGE 64
// how many frames the shards fly, how fast they start up and fall back, how fast they grow and how big they get
#define PIECES_FRAMES 80
#define PIECES_RISE -0x200
#define PIECES_FALL 40
#define PIECES_GROWTH 1
#define PIECES_BIGGEST 0x200
// how far each pair of shards turns a frame
#define PIECES_TURN_FAST 42
#define PIECES_TURN_SLOW 14
// a sprite turned, at twice its size, by one of the console's matrices
#define SPRITE_ROTATED(matrix) ((matrix) | 0x20 | 0x40)
// what `from` points at copied to `to`, and `from` pointed at the copy: the original names the copy's place in the
// copy itself, which the console's compiler takes after where from; elsewhere that order has to be written out
#ifdef MATCHING
#define COPY_ON(from, to) DMA3_COPY16(from, (from = (to)), sizeof(*(from)))
#else
#define COPY_ON(from, to) { DMA3_COPY16(from, to, sizeof(*(from))) from = (to); }
#endif

/** How a shard is turned, stretched and placed. The console's compiler made every struct a whole number of words
 *  long, so each takes 12 bytes in the shards' task. */
struct PieceTransform {
  /* 0x00 */ s16 rotation;
  /* 0x02 */ s16 scaleX;
  /* 0x04 */ s16 scaleY;
  /* 0x06 */ s16 x;
  /* 0x08 */ s16 y;
  /* 0x0A */ u16 unused;
};

/** The task of an ice block's four shards: two small and two large, how each is turned, stretched and placed, the
 *  frames they have flown, and how fast they go up, in 256ths of a pixel. */
struct IceBlockShards {
  /* 0x00 */ struct Sprite s1;
  /* 0x30 */ struct Sprite s2;
  /* 0x60 */ struct Sprite s3;
  /* 0x90 */ struct Sprite s4;
  /* 0xC0 */ struct PieceTransform transform1;
  /* 0xCC */ struct PieceTransform transform2;
  /* 0xD8 */ struct PieceTransform transform3;
  /* 0xE4 */ struct PieceTransform transform4;
  /* 0xF0 */ u16 frames;
  /* 0xF2 */ s16 qSpeedY;
};

/** CreateIceBlockShards, 0x08091780: an ice block's four shards at a place from the middle the screen turns
 *  about: a small one and a large one where the block was, and the same pair 16 pixels above. Each is turned by
 *  a matrix of its own, starting at its size and flying up. */
void CreateIceBlockShards(s16 x, s16 y) {
  struct Task *t = TaskCreate(CODE(Task_IceBlockShards), sizeof(struct IceBlockShards), 0x2000, 0,
                              CODE(TaskDestructor_IceBlockShards));
  struct IceBlockShards *shards = TASK_DATA(t);
  struct Sprite *s = &shards->s1;
  struct PieceTransform *tf = &shards->transform1;

  shards->frames = 0;
  shards->qSpeedY = PIECES_RISE;

  // a small shard
  s->graphics.dest = VramMalloc(TILES_ICE_SHARDS_SMALL);
  s->oamFlags = SPRITE_OAM_ORDER(8);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_ICE_SHARDS_SMALL;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_ROTATED(16);

  tf->rotation = 0;
  tf->scaleX = 0x100;
  tf->scaleY = 0x100;
  tf->x = x;
  tf->y = y;
  UpdateSpriteAnimation(s);

  // the same, above it
  COPY_ON(s, &shards->s2);
  COPY_ON(tf, &shards->transform2);

  s->frameFlags = SPRITE_ROTATED(17);
  tf->y = y - 16;

  // a large shard, where the block was
  s = &shards->s3;
  COPY_ON(tf, &shards->transform3);

  s->graphics.dest = VramMalloc(TILES_ICE_SHARDS_LARGE);
  s->oamFlags = SPRITE_OAM_ORDER(8);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_ICE_SHARDS_LARGE;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_ROTATED(18);

  tf->y = y;
  UpdateSpriteAnimation(s);

  // the same, above it
  COPY_ON(s, &shards->s4);
  COPY_ON(tf, &shards->transform4);

  s->frameFlags = SPRITE_ROTATED(19);
  tf->y = y - 16;
}

/** A shard of the block for a frame, before it's shown: risen or fallen by the shards' speed, its place in the
 *  stage kept, and moved onto the screen and `dx` across. */
#define PIECE_ONTO_SCREEN(dx)    \
  tf->y += shards->qSpeedY >> 8; \
  stageX = tf->x;                \
  stageY = tf->y;                \
  tf->x -= gStageCamera.x;       \
  tf->y -= gStageCamera.y;       \
  tf->x += (dx);

/** The same shard at the shards' size, turned by `turn`, given the next of the console's matrices and shown, then
 *  put back at its place in the stage. */
#define PIECE_SHOWN(turn)             \
  tf->scaleX = scale;                 \
  tf->scaleY = scale;                 \
  tf->rotation += (turn);             \
  s->frameFlags &= ~0x1F;             \
  s->frameFlags |= gOamMatrixIndex++; \
  sa2__sub_8004E14(s, tf);            \
  DisplaySprite(s);                   \
  tf->x = stageX;                     \
  tf->y = stageY;

/** Task_IceBlockShards, 0x08091948: an ice block's four shards flying apart: up, then falling faster each frame,
 *  the two of each size spreading to either side and turning opposite ways, and all growing a little. Then
 *  they're gone. */
void Task_IceBlockShards(void) {
  struct IceBlockShards *shards = TASK_DATA(gCurTask);
  struct Sprite *s = &shards->s1;
  struct PieceTransform *tf;
  u16 stageX, stageY;
  s16 scale;

  if (shards->frames++ > PIECES_FRAMES) {
    TaskDestroy(gCurTask);
    return;
  }

  shards->qSpeedY += PIECES_FALL;

  // the first small shard, which works out the shards' size from its own
  tf = &shards->transform1;
  PIECE_ONTO_SCREEN(-shards->frames * 2)
  scale = tf->scaleX + PIECES_GROWTH;
  if (scale > PIECES_BIGGEST) {
    scale = PIECES_BIGGEST;
  }
  PIECE_SHOWN(-PIECES_TURN_FAST)

  s = &shards->s2;
  tf = &shards->transform2;
  PIECE_ONTO_SCREEN(shards->frames)
  PIECE_SHOWN(PIECES_TURN_FAST)

  s = &shards->s3;
  tf = &shards->transform3;
  PIECE_ONTO_SCREEN(shards->frames * 2)
  PIECE_SHOWN(PIECES_TURN_SLOW)

  s = &shards->s4;
  tf = &shards->transform4;
  PIECE_ONTO_SCREEN(-shards->frames)
  PIECE_SHOWN(-PIECES_TURN_SLOW)
}

/** TaskDestructor_IceBlockShards, 0x08091F08: the shards gone, the tiles of the small and the large given back. */
void TaskDestructor_IceBlockShards(struct Task *t) {
  struct IceBlockShards *shards = TASK_DATA(t);

  VramFree(shards->s1.graphics.dest);
  VramFree(shards->s3.graphics.dest);
}
