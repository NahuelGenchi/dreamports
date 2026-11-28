// Secret Base's background: its sky outside, and its walls inside, each line moved by the H-blank's copy.
#include "stage_init.h"

s32 Div(s32 num, s32 denom);

/** StageBgUpdate_Zone2_Interior, 0x0803E844: Secret Base's background inside its walls, background 3 a quarter as
 *  fast as the camera, and each of its lines moved by the H-blank's copy: its wall in four bands of 64 lines, each
 *  shown from where the band before ends, then three thin bars of 16 lines at half the camera's speed, 32 and 64
 *  pixels apart, and one bar of 24 lines at two thirds of it in front. */
void StageBgUpdate_Zone2_Interior(s32 x, s32 y) {
  struct StageCamera *cam = &gStageCamera;
  s32 scrollX, scrollY;
  u32 *offsets;
  s32 line, value, band, wallY;
  s32 i, top;

  gBgScrollRegs[3][0] = cam->unk28 = scrollX = (x >> 2) % 256u;
  gBgScrollRegs[3][1] = cam->unk2A = scrollY = (y >> 2) % 256u;

  gFlags |= FLAGS_EXECUTE_HBLANK_COPY;
  gHBlankCopyTarget = (void *)0x0400001C;
  gHBlankCopySize = 4;

  offsets = gBgOffsetsHBlankPrimary;
  wallY = scrollY % 64u;

  // the wall's first band, from the line it starts above the screen
  band = 0;
  value = ((wallY - band) << 16) | scrollX;
  for (line = -wallY; line < -wallY + 64; line++) {
    if (line >= 0) *offsets++ = value;
  }

  // its second, whole on the screen
  band += 64;
  value = ((wallY - band) << 16) | scrollX;
  for (; line < -wallY + (band + 64); line++) *offsets++ = value;

  // its third and fourth, down to the screen's last line
  band += 64;
  value = ((wallY - band) << 16) | scrollX;
  for (; line < -wallY + (band + 64); line++) {
    if (line < DISPLAY_HEIGHT) *offsets++ = value;
  }

  band += 64;
  value = ((wallY - band) << 16) | scrollX;
  for (; line < -wallY + (band + 64); line++) {
    if (line < DISPLAY_HEIGHT) *offsets++ = value;
  }

  // the three thin bars, each where its own lines are
  for (i = 0; i < 3; i++) {
    scrollX = ((x >> 1) + (i << 5)) & 0xFF;
    scrollY = ((y >> 1) + (i << 6)) & 0xFF;
    scrollY = -scrollY & 0xFF;
    offsets = gBgOffsetsHBlankPrimary;
    for (line = scrollY - 16; line < scrollY; line++) {
      if (line < 0) continue;
      if (line < DISPLAY_HEIGHT) {
        value = ((80 - scrollY) << 16) | scrollX;
        offsets[line] = value;
      }
    }
  }

  // and the big bar in front
  scrollX = (((x << 1) / 3) + (i << 5)) & 0xFF;
  scrollY = (((y << 1) / 3) + (i << 6) + (i << 5)) & 0xFF;
  top = -scrollY & 0xFF;
  offsets = gBgOffsetsHBlankPrimary;
  for (line = top - 24; line < top; line++) {
    if (line < 0) continue;
    if (line < DISPLAY_HEIGHT) {
      value = ((104 - top) << 16) | scrollX;
      offsets[line] = value;
    }
  }
}

/** StageBgUpdate_Zone2Act1, 0x0803F820: Secret Base act 1's background: outside, up to x 1487 of the stage, its sky
 *  moved by a 78th of the camera across and held at its bottom, and the walls inside past that. */
void StageBgUpdate_Zone2Act1(s32 x, s32 y) {
  struct StageCamera *cam = &gStageCamera;

  x -= cam->unk10;
  y -= cam->unk12;

  if (x < 1488) {
    gBgScrollRegs[3][0] = cam->unk28 = Div(x * 16, 78 * 16);
    gBgScrollRegs[3][1] = cam->unk2A = 512 - DISPLAY_HEIGHT;
  } else {
    StageBgUpdate_Zone2_Interior(x, y);
  }
}
