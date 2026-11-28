// Sprites and their animations.
#include "core.h"
#include "sprite.h"

/** animCmd_JumpBack, 0x08004AF0: the animation goes back as many words as the command says, and goes on. */
s32 animCmd_JumpBack(void *cursor, struct Sprite *s) {
  struct ACmdJumpBack *cmd = cursor;

  s->animCursor -= cmd->offset;
  return 1;
}

/** animCmd_End, 0x08004AFC: the animation is over. */
s32 animCmd_End(void *cursor, struct Sprite *s) {
  s->frameFlags |= SPRITE_FLAG_ANIM_OVER;
  return 0;
}

/** The animation command that plays a sound: its number, then the sound's. */
struct ACmdPlaySoundEffect {
  /* 0x00 */ s32 cmdId;
  /* 0x04 */ u16 songId;
};

/** animCmd_PlaySoundEffect, 0x08004B0C: the animation plays a sound, and goes on past the command's two words. */
s32 animCmd_PlaySoundEffect(void *cursor, struct Sprite *s) {
  struct ACmdPlaySoundEffect *cmd = cursor;

  s->animCursor += 2;
  m4aSongNumStart(cmd->songId);
  return 1;
}

/** How a sprite is turned, stretched and placed: TransformSprite's second value, as the player's sprite info starts. */
struct SpriteTransform {
  /* 0x00 */ s16 rotation;
  /* 0x02 */ s16 scaleX;
  /* 0x04 */ s16 scaleY;
  /* 0x06 */ s16 x;
  /* 0x08 */ s16 y;
};

extern const s16 gSineTable[1280];
s32 Div(s32 num, s32 denom);

/** The halfword of the turn and stretch values `which` (0 to 3) of set `set` in the OAM buffer. */
#define AFFINE_PARAM(set, which) (*(s16 *)&gOamBuffer[(set) * 4 + (which)].fractional)

/** TransformSprite, 0x080037D0: a sprite turned by its rotation and stretched by its two scales, its set of the
 *  console's turn and stretch values worked out, and its place moved so it turns about its frame's own offset. */
void TransformSprite(struct Sprite *s, struct SpriteTransform *transform) {
  const struct SpriteDimensions *dims = s->dimensions;
  u16 set;
  s16 cosine, sine;
  s16 scaleX, scaleY;
  s16 m[4];
  s16 inverse;
  s32 posX, posY;
  s32 fromX, fromY;
  u16 width, height;

  if (dims == (const struct SpriteDimensions *)-1) return;

  set = s->frameFlags & 0x1F;
  cosine = gSineTable[(transform->rotation & 0x3FF) + 256] >> 6;
  sine = gSineTable[transform->rotation & 0x3FF] >> 6;
  scaleX = transform->scaleX;
  scaleY = transform->scaleY;

  // the console's values undo the stretch: one over each scale, turned
  inverse = Div(0x10000, scaleX);
  AFFINE_PARAM(set, 0) = (cosine * inverse) >> 8;
  inverse = Div(0x10000, scaleX);
  AFFINE_PARAM(set, 1) = (sine * inverse) >> 8;
  inverse = Div(0x10000, scaleY);
  AFFINE_PARAM(set, 2) = (-sine * inverse) >> 8;
  inverse = Div(0x10000, scaleY);
  AFFINE_PARAM(set, 3) = (cosine * inverse) >> 8;

  // the sprite's own turn and stretch, by the scales' sizes, to move its place by
  if (transform->scaleX < 0) scaleX = -transform->scaleX;
  if (transform->scaleY < 0) scaleY = -transform->scaleY;
  m[0] = (cosine * scaleX) >> 8;
  m[1] = (-sine * scaleX) >> 8;
  m[2] = (sine * scaleY) >> 8;
  m[3] = (cosine * scaleY) >> 8;

  posX = transform->x;
  posY = transform->y;

  // the frame's offset, from its other side when it's flipped
  width = dims->width;
  if (transform->scaleX > 0) {
    fromX = dims->offsetX;
  } else {
    fromX = (s16)(width - dims->offsetX);
  }
  height = dims->height;
  if (transform->scaleY > 0) {
    fromY = dims->offsetY;
  } else {
    fromY = (s16)(height - dims->offsetY);
  }
  fromX -= width >> 1;
  fromY -= height >> 1;

  posX -= (m[0] * fromX + m[1] * fromY + ((width >> 1) << 8)) >> 8;
  posY -= (m[2] * fromX + m[3] * fromY + ((height >> 1) << 8)) >> 8;
  s->x = posX;
  s->y = posY;
}
