// Drisame: a fish frozen in a block of ice on Ice Mountain. It waits in its block until the player comes near
// on its left or right, then the block shatters and the fish darts straight at where he was.
#include "core.h"
#include "malloc.h"
#include "sprite.h"
#include "stage_init.h"
#include "stage_objects.h"
#include "task.h"
#include "drisame.h"

void *memcpy(void *dest, const void *src, unsigned int n);

// the block's sprites and the tiles each takes
#define ANIM_DRISAME_ICE_LARGE 579
#define TILES_DRISAME_ICE_LARGE 4
#define ANIM_DRISAME_ICE_SMALL 580
#define TILES_DRISAME_ICE_SMALL 1
#define ANIM_DRISAME_ICE_WHOLE 573
#define TILES_DRISAME_ICE_WHOLE 28
// the pieces, thrown up at two speeds in 256ths of a pixel a frame, falling 20 a frame faster
#define PIECE_THROW_UP_FIRST (-256)
#define PIECE_THROW_UP_SECOND (-336)
#define PIECE_GRAVITY 20
// how many frames the pieces fly for
#define SHATTER_FRAMES 30

/** Drisame's ice block: its whole sprite and the two sprites its pieces are drawn with, where it was made,
 *  where its four pieces are and how fast they go, in quarter pixels across and 256ths up, and whether the
 *  fish has broken out of it. */
struct DrisameIceBlock {
  /* 0x00 */ struct Sprite large;
  /* 0x30 */ struct Sprite small;
  /* 0x60 */ struct Sprite whole;
  /* 0x90 */ s16 spawnX;
  /* 0x92 */ s16 spawnY;
  /* 0x94 */ s16 pieceX[4];
  /* 0x9C */ s16 pieceY[4];
  /* 0xA4 */ s16 pieceQX[4];
  /* 0xAC */ s16 pieceVX[4];
  /* 0xB4 */ s16 pieceVY[4];
  /* 0xBC */ u8 shatterTimer;
  /* 0xBD */ u8 shattered;
  /* 0xBE */ u8 fillerBE[192 - 0xBE];
};

/** Task_DrisameIceBlock, 0x08072F78: Drisame's block whole, where it was made, until the fish breaks out of
 *  it: then its pieces take over from the next frame, this frame still drawing it whole. Gone once its place
 *  and its sprite are both off the screen. */
void Task_DrisameIceBlock(void) {
  struct DrisameIceBlock *block = TASK_DATA(gCurTask);
  struct Sprite *s = &block->whole;
  s16 spawnX = block->spawnX;
  s16 spawnY = block->spawnY;

  s->x = spawnX - gStageCamera.x;
  s->y = spawnY - gStageCamera.y;

  if (IS_OUT_OF_DISPLAY_RANGE(spawnX, spawnY) && IS_OUT_OF_CAM_RANGE(s->x, s->y)) {
    TaskDestroy(gCurTask);
    return;
  }

  if (block->shattered) {
    gCurTask->main = CODE(Task_DrisameIceBlockShatter);
  }

  UpdateSpriteAnimation(s);
  s->x = spawnX - gStageCamera.x;
  s->y = spawnY - gStageCamera.y;
  DisplaySprite(s);
}

/** Task_DrisameIceBlockShatter, 0x0807306C: Drisame's block in pieces, each piece moving only two frames in
 *  every four, barriers drawn large and small in turn. Gone after thirty frames. */
void Task_DrisameIceBlockShatter(void) {
  struct DrisameIceBlock *block = TASK_DATA(gCurTask);
  struct Sprite *large = &block->large;
  struct Sprite *small = &block->small;
  s32 i;

  if ((s8)(++block->shatterTimer) > SHATTER_FRAMES - 1) {
    TaskDestroy(gCurTask);
    return;
  }

  UpdateSpriteAnimation(large);
  UpdateSpriteAnimation(small);

  if ((block->shatterTimer & 2) == 0) return;

  for (i = 0; i < 4; i++) {
    block->pieceQX[i] += block->pieceVX[i];
    block->pieceX[i] = block->pieceQX[i] / 4;
    block->pieceVY[i] += PIECE_GRAVITY;
    block->pieceY[i] += block->pieceVY[i] >> 8;
    if (i & 1) {
      large->x = block->pieceX[i] - gStageCamera.x;
      large->y = block->pieceY[i] - gStageCamera.y;
      DisplaySprite(large);
    } else {
      small->x = block->pieceX[i] - gStageCamera.x;
      small->y = block->pieceY[i] - gStageCamera.y;
      DisplaySprite(small);
    }
  }
}

/** TaskDestructor_IceBlock, 0x080731C8: the block gone, all three sprites' tiles given back. */
void TaskDestructor_IceBlock(struct Task *t) {
  struct DrisameIceBlock *block = TASK_DATA(t);

  VramFree(block->large.graphics.dest);
  VramFree(block->small.graphics.dest);
  VramFree(block->whole.graphics.dest);
}
