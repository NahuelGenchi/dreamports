// Drawing menu text and tile strips as OAM sprites, from the table kept in gTask_03006240.
#include "ui_draw.h"
#include "time.h"
#include "wide.h"

extern void *iwram_end;
struct OamData *OamMalloc(u8 order);

void SetAffineParams(u16 angle, s16 scaleX, s16 scaleY, u16 set);

// a letter as big as it is, neither turned nor stretched
#define SCALE_NONE 0x100

/** UiDrawTextTurned, 0x08052C50: draws a row of letters see-through, turned and stretched at double size as the box
 *  says, or plain when it asks for neither. */
void UiDrawTextTurned(const u8 *text, struct UiTurnedText *box) {
  struct Strc0 *slot;
  struct OamData *oam;
  s32 set;
  s32 turned;
  s32 col;

  slot = &*(struct Strc0 *)((u8 *)TASK_DATA(gTask_03006240) + 0);
  slot = &slot[box->slot];
#ifndef MATCHING
  // (which of the UI's pictures these entries of the list are of, for the widescreen view: wide.h)
  gWideSprites.ui_now = (uint8_t)(box->slot + 1);
#endif

  if (box->rotation == 0 && box->scaleX == SCALE_NONE && box->scaleY == SCALE_NONE) {
    set = 0;
    turned = 0;
  } else {
    SetAffineParams(box->rotation, box->scaleX, box->scaleY, box->set);
    set = box->set;
    turned = 3;
  }

  for (col = 0; col < box->length; col++) {
    oam = OamMalloc(box->order >> 3);
    if (iwram_end == oam) break;

    oam->attr0 = (slot->unk9 << 14) | (u8)box->y | (turned << 8) | 0x400;
    oam->attr1 = (slot->unk8 << 14) | (set << 9) | ((slot->unkA * col * 8 + box->x) & 0x1FF);
    oam->attr2 = (box->palette << 12) + (slot->unk0 + slot->unk4 * (text[col] - 0x20));
  }
#ifndef MATCHING
  gWideSprites.ui_now = 0;
#endif
}

/** 0x08052E0C, sub_8052E40: draws a row of UI tiles as OAM sprites turned and stretched by the box's set of the
 *  console's turn and stretch values, at double size, each `unk0` 32nds of a pixel after the one before. */
void sub_8052E40(const u8 *text, struct GameOverB *box) {
  struct Strc0 *slot;
  struct OamData *oam;
  s32 set;
  s32 turned;
  s32 attr2;
  s32 col;

  slot = &*(struct Strc0 *)((u8 *)TASK_DATA(gTask_03006240) + 0);
  slot = &slot[box->unk10];
#ifndef MATCHING
  // (which of the UI's pictures these entries of the list are of, for the widescreen view: wide.h)
  gWideSprites.ui_now = (uint8_t)(box->unk10 + 1);
#endif

  set = box->unk6;
  // turned and stretched, and drawn twice its size so nothing turned is cut off
  turned = 3;
  for (col = 0; col < box->unkE; col++) {
    oam = OamMalloc(box->unk8 >> 3);
    if (iwram_end == oam) break;

    oam->attr0 = (slot->unk9 << 14) + (turned << 8) + (box->unkC & 0x1FF);
    oam->attr1 = (slot->unk8 << 14) + (set << 9) + ((box->unk0 * col) >> 5) + box->qUnkA;
    attr2 = box->unk12 << 12;
    attr2 += slot->unk0 + slot->unk4 * (text[col] - 0x20);
    oam->attr2 = attr2;
  }
#ifndef MATCHING
  gWideSprites.ui_now = 0;
#endif
}

/** 0x08052F44, sub_8052F78: draws a row or grid of UI tiles as semi-transparent OAM sprites, stepping horizontally by
 *  the slot's tile width and vertically by its height. */
void sub_8052F78(const char *text, struct GameOverB *box) {
  struct Strc0 *slot;
  u16 base[4];
  struct OamData *oam;
  s32 stepX;
  s32 stepY;
  s32 col;
  s32 row;

  slot = &*(struct Strc0 *)((u8 *)TASK_DATA(gTask_03006240) + 0);
  slot = &slot[box->unk10];
#ifndef MATCHING
  // (which of the UI's pictures these entries of the list are of, for the widescreen view: wide.h)
  gWideSprites.ui_now = (uint8_t)(box->unk10 + 1);
#endif
  stepX = slot->unkA * 8;
  stepY = slot->unkB * 8;

  base[0] = (slot->unk9 << 14) + (box->unkC & 0xFF) + 0x400;
  base[1] = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
  base[2] = (box->unk12 << 12) | (slot->unk0 & 0x3FF);

  if (box->unk16 != 0) {
    for (col = 0; col < box->unkE; col++) {
      oam = OamMalloc(box->unk8 >> 3);
      if (iwram_end == oam) break;
#ifndef MATCHING
      WideSpriteAt(box->qUnkA + stepX * col, box->unkC);
#endif

      oam->attr0 = base[0];
      oam->attr1 = base[1];
      base[1] += stepX;
      oam->attr2 = ((u8)text[col] - 0x20) * slot->unk4 + base[2];
    }
  } else {
    for (row = 0; row < box->unk14; row++) {
      base[1] = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
      for (col = ((-box->qUnkA) & 0x1FF) >> 7; col < box->unkE; col++) {
        oam = OamMalloc(box->unk8 >> 3);
        if (iwram_end == oam) break;
#ifndef MATCHING
        WideSpriteAt(box->qUnkA + stepX * (col - (((-box->qUnkA) & 0x1FF) >> 7)), box->unkC + stepY * row);
#endif

        oam->attr0 = base[0];
        oam->attr1 = base[1];
        base[1] += stepX;
        oam->attr2 = ((u8)text[col] - 0x20) * slot->unk4 + base[2];
      }
      {
        s32 attr0 = base[0];
        base[0] = stepY + attr0;
      }
    }
  }
#ifndef MATCHING
  gWideSprites.ui_now = 0;
#endif
}

/** UiDrawTextFade, 0x08053098: draws a row or grid of UI tiles as opaque OAM sprites, all at the box's OAM order,
 *  stepping horizontally by the slot's tile width and vertically by its height. */
void UiDrawTextFade(const char *text, struct GameOverB *box) {
  struct Strc0 *slot;
  struct OamData base;
  struct OamData *oam;
  s32 stepX;
  s32 stepY;
  s32 col;
  s32 row;

  slot = &((struct Task_3006240 *)TASK_DATA(gTask_03006240))->unk0[box->unk10];
#ifndef MATCHING
  // (which of the UI's pictures these entries of the list are of, for the widescreen view: wide.h)
  gWideSprites.ui_now = (uint8_t)(box->unk10 + 1);
#endif
  stepX = slot->unkA * 8;
  stepY = slot->unkB * 8;

  base.attr0 = (slot->unk9 << 14) + (u8)box->unkC;
  base.attr1 = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
  base.attr2 = (box->unk12 << 12) | (slot->unk0 & 0x3FF);

  if (box->unk16 != 0) {
    for (col = 0; col < box->unkE; col++) {
      oam = OamMalloc(box->unk8 >> 3);
      if (iwram_end == oam) break;
#ifndef MATCHING
      WideSpriteAt(box->qUnkA + stepX * col, box->unkC);
#endif

      oam->attr0 = base.attr0;
      oam->attr1 = base.attr1;
      base.attr1 += stepX;
      oam->attr2 = ((u8)text[col] - 0x20) * slot->unk4 + base.attr2;
    }
  } else {
    for (row = 0; row < box->unk14; row++) {
      base.attr1 = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
      for (col = ((-box->qUnkA) & 0x1FF) >> 7; col < box->unkE; col++) {
        oam = OamMalloc(box->unk8 >> 3);
        if (iwram_end == oam) break;
#ifndef MATCHING
        WideSpriteAt(box->qUnkA + stepX * (col - (((-box->qUnkA) & 0x1FF) >> 7)), box->unkC + stepY * row);
#endif

        oam->attr0 = base.attr0;
        oam->attr1 = base.attr1;
        base.attr1 += stepX;
        oam->attr2 = ((u8)text[col] - 0x20) * slot->unk4 + base.attr2;
      }
      base.attr0 += stepY;
    }
  }
#ifndef MATCHING
  gWideSprites.ui_now = 0;
#endif
}

/** 0x080531E8, sub_805321C: draws a row or grid of UI tiles as opaque OAM sprites, advancing the OAM order by column. */
void sub_805321C(const u8 *text, struct GameOverB *box) {
  struct Strc0 *slot;
  struct OamData base;
  struct OamData *oamBuf;
  struct OamData *oam;
  s32 stepX;
  s32 stepY;
  s32 a;
  s32 col;
  s32 row;

  slot = &*(struct Strc0 *)((u8 *)TASK_DATA(gTask_03006240) + 0);
  slot = &slot[box->unk10];
#ifndef MATCHING
  // (which of the UI's pictures these entries of the list are of, for the widescreen view: wide.h)
  gWideSprites.ui_now = (uint8_t)(box->unk10 + 1);
#endif
  stepX = slot->unkA * 8;
  stepY = slot->unkB * 8;

  oamBuf = &base;
  a = (slot->unk9 << 14) + (u8)box->unkC;
  oamBuf->attr0 = a;
  base.attr1 = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
  base.attr2 = (box->unk12 << 12) | (slot->unk0 & 0x3FF);

  if (box->unk16 != 0) {
    for (col = 0; col < box->unkE; col++) {
      oam = OamMalloc((box->unk8 + col) >> 3);
      if (iwram_end == oam) break;
#ifndef MATCHING
      WideSpriteAt(box->qUnkA + stepX * col, box->unkC);
#endif

      oam->attr0 = base.attr0;
      oam->attr1 = base.attr1;
      base.attr1 += stepX;
      oam->attr2 = (text[col] - 0x20) * slot->unk4 + base.attr2;
    }
  } else {
    for (row = 0; row < box->unk14; row++) {
      base.attr1 = (slot->unk8 << 14) + (box->qUnkA & 0x1FF);
      for (col = ((-box->qUnkA) & 0x1FF) >> 7; col < box->unkE; col++) {
        oam = OamMalloc((box->unk8 + col) >> 3);
        if (iwram_end == oam) break;
#ifndef MATCHING
        WideSpriteAt(box->qUnkA + stepX * (col - (((-box->qUnkA) & 0x1FF) >> 7)), box->unkC + stepY * row);
#endif

        oam->attr0 = base.attr0;
        oam->attr1 = base.attr1;
        base.attr1 += stepX;
        oam->attr2 = (text[col] - 0x20) * slot->unk4 + base.attr2;
      }
      base.attr0 += stepY;
    }
  }
#ifndef MATCHING
  gWideSprites.ui_now = 0;
#endif
}

/** 0x08053594, sub_80535C8: updates the tile stride and sprite shape of one graphics slot in gTask_03006240. */
void sub_80535C8(const struct Strc0 *src, u8 slot) {
  struct Task_3006240 *taskData = TASK_DATA(gTask_03006240);
  struct Strc0 *dst = &taskData->unk0[slot];

  dst->unk4 = src->unk4;
  dst->unk8 = src->unk8;
  dst->unk9 = src->unk9;
  dst->unkA = src->unkA;
  dst->unkB = src->unkB;
  TIME(0x08053594, 0x080535C0, BACK, IW, IW, IW, IW, IW, IW, IW, IW, IW, IW, IW, IW);
}
