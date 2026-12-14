// The stage's HUD: its task and its pictures, in C.
#include "stage_init.h"
#include "ui.h"
#include "ui_draw.h"
#include "extra_hooks.h"

struct StageUiGraphic {
  /* 0x00 */ const u8 *tiles;
  /* 0x04 */ const u16 *palette;
  /* 0x08 */ s32 unk8;
  /* 0x0C */ u32 unkC;
  /* 0x10 */ u32 unk10;
  /* 0x14 */ u32 unk14;
  /* 0x18 */ u32 unk18;
};

extern struct StageUiGraphic gUiGraphics[];

/** The HUD's time, as its task draws it: minutes, a colon, two of seconds, a colon and two of hundredths. */
struct StageHudDigits {
  /* 0x00 */ u8 unk0;
  /* 0x01 */ u8 unk1;
  /* 0x02 */ u8 unk2;
  /* 0x03 */ u8 unk3;
  /* 0x04 */ u8 unk4;
  /* 0x05 */ u8 unk5;
  /* 0x06 */ u8 unk6;
  /* 0x07 */ u8 filler7[1];
};

/** The HUD's task's own memory: each counter's digits as UI characters, a digit being its value and 0x20. */
struct StageHud {
  /* 0x00 */ u8 rings[3];
  /* 0x03 */ u8 filler3[0x0D];
  /* 0x10 */ u8 score[10];
  /* 0x1A */ u8 filler1A[6];
  /* 0x20 */ struct StageHudDigits digits;
  /* 0x28 */ u8 filler28[8];
  /* 0x30 */ u8 lives;
  /* 0x31 */ u8 filler31[0x0F];
  /* 0x40 */ u16 unk40;
  /* 0x42 */ u8 filler42[2];
  /* 0x44 */ u16 ringCount;
  /* 0x46 */ u8 filler46[2];
  /* 0x48 */ u16 noRingsBlink;
  /* 0x4A */ u8 filler4A[6];
};

/** The byte of the save the HUD reads as the time limit being off, 0x1A in the original. */
#define SAVE_TIME_LIMIT_OFF (gLoadedSaveGame.language)

/** The HUD's pictures as UI characters: the rings' blink when there are none, and the HUD's labels. */
extern const char gUnknown_08658070[];
extern const char gUnknown_08658074[];
/** The time's tables: each minute's first frame as seconds and frames, and each value's two digits. */
extern const s16 gUnknown_08657FE0[];
extern const u16 gUnknown_0865805A[];
extern const u8 gUnknown_08657EF0[];
extern const u8 gUnknown_08657F68[];

s32 Div(s32 num, s32 denom);
s32 Mod(s32 num, s32 denom);

void UiDrawTextFade(const char *text, struct GameOverB *box);
void Task_StageHudMain(void);
void StageHudDrawTimer(u32 courseTime);
void StageHudDrawCounters(void);
void CreateStageHud(void);
void LoadStageHudGfx(void);

/** Task_StageHudMain, 0x080536B0: the HUD's labels and the life counter's face, the rings', score's, time's and
 *  lives' digits worked out and drawn, and the timer's tick as the time runs out. */
void Task_StageHudMain(void) {
  struct GameOverB box;
  struct StageHud *hud;
  u8 *digits;
  s32 value;
  s32 tens;
  s32 i;
#ifdef MATCHING
  // the original's compiler kept the count of lives in r1 and their digit in r0
  register u32 count asm("r1");
  register s32 lives asm("r0");
#else
  u32 count;
  s32 lives;
#endif

  box.qUnkA = -2;
  box.unkC = -1;
  box.unkE = 1;
  box.unk8 = 24;
  box.unk10 = 3;
  box.unk12 = 6;
  box.unk16 = 1;
  UiDrawTextFade(gUnknown_08658074, &box);

  if (gGameMode == 0) {
    box.unkC = 144;
    box.qUnkA = 2;
    box.unk10 = 1;
    box.unk12 = gSelectedCharacter;
    UiDrawTextFade(gUnknown_08658074, &box);
  }

  hud = TASK_DATA(gCurTask);
  if (gUnknown_03004FEC > 999) {
    hud->rings[0] = 0x29;
    hud->rings[1] = 0x29;
    hud->rings[2] = 0x29;
  } else {
    value = gUnknown_03004FEC;
    for (i = 0; i < 3; i++) {
      tens = Div(value, 10);
      hud->rings[2 - i] = value - ((tens << 3) + (tens << 1)) + 0x20;
      value = tens;
    }
  }

  *(u16 *)((u8 *)TASK_DATA(gCurTask) + 0x44) = gUnknown_03004FEC;
  digits = (u8 *)TASK_DATA(gCurTask) + 0x10;
  digits[9] = 0;

  value = gUnknown_03005030;
  for (i = 8; i >= 0; i--) {
    tens = Div(value, 10);
    digits[i] = value - ((tens << 3) + (tens << 1)) + 0x20;
    value = tens;
  }

  StageHudDrawTimer(gUnknown_03005034);

  digits = (u8 *)TASK_DATA(gCurTask) + 0x30;
  lives = gUnknown_03005024;
  count = lives;
  if (count > 9) {
    lives = 0x29;
  } else if (count != 0) {
    lives += 0x1F;
  } else {
    lives = 0x20;
  }
  *digits = lives;

  StageHudDrawCounters();

  if (SAVE_TIME_LIMIT_OFF != 1 || gGameMode != 0) {
    if (gStageFlags & 4) {
      // the time counts down: a tick each second of its last twenty
      if (gUnknown_03005034 < 1200 && Mod(gUnknown_03005034, 60) == 0 && gUnknown_03005034 != 0) {
        m4aSongNumStart(139);
      }
    } else if (gUnknown_03005034 > 34800) {
      // the time counts up: a tick each second of the twenty before ten minutes
      if (Mod(gUnknown_03005034, 60) == 0 && gUnknown_03005034 < 36000) {
        m4aSongNumStart(139);
      }
    }
  }
}

/** StageHudDrawTimer, 0x08053A5C: the time's digits for the frames given, red for sixteen frames in each thirty-two
 *  of the last minute, all nines once ten minutes have gone, and its two colons. */
void StageHudDrawTimer(u32 courseTime) {
  struct StageHudDigits *digits = &((struct StageHud *)TASK_DATA(gCurTask))->digits;
  s16 red;
  s32 seconds;
  s32 minutes;
  s32 frames;

  if (gStageFlags & 4) {
    if (gUnknown_03005034 < 3600 && (gUnknown_03005120 & 0x10)) {
      red = 11;
    } else {
      red = 0;
    }
  } else {
    if (gUnknown_03005034 > 32400 && (gUnknown_03005120 & 0x10)) {
      red = 11;
    } else {
      red = 0;
    }
  }

  if (SAVE_TIME_LIMIT_OFF == 1 && gGameMode == 0) red = 0;

  if (courseTime >= 36000) {
    digits->unk6 = red + 0x29;
    digits->unk5 = red + 0x29;
    digits->unk3 = red + 0x29;
    digits->unk2 = red + 0x25;
    digits->unk0 = red + 0x29;
  } else {
    seconds = Div(courseTime, 60);
    minutes = Div(seconds, 60);
    seconds -= gUnknown_08657FE0[minutes];
    frames = courseTime - gUnknown_08657FE0[seconds];
    frames -= gUnknown_0865805A[minutes];
    frames *= 2;
    digits->unk6 = red + gUnknown_08657EF0[frames + 1];
    digits->unk5 = red + gUnknown_08657EF0[frames];
    digits->unk3 = red + gUnknown_08657F68[seconds * 2 + 1];
#ifdef MATCHING
    {
      // the original's compiler kept the tens of the seconds' address in r1
      register const u8 *tens asm("r1") = &gUnknown_08657F68[seconds * 2];
      digits->unk2 = red + *tens;
    }
#else
    digits->unk2 = red + gUnknown_08657F68[seconds * 2];
#endif
    digits->unk0 = red + gUnknown_08657F68[minutes * 2 + 1];
  }

  digits->unk1 = red + 0x2A;
  digits->unk4 = red + 0x2A;
}

/** StageHudDrawCounters, 0x08053B78: draws the rings' digits, blinking when there are none, the score with no
 *  leading blanks, the time, and the lives in a game of one. */
void StageHudDrawCounters(void) {
  struct StageHud *hud = TASK_DATA(gCurTask);
  const u8 *text = hud->rings;
  u8 blink = hud->noRingsBlink;
  struct GameOverB box;
  u8 i;
  s32 shown;

  box.unkC = 5;
  box.unk12 = 6;
  box.unk8 = 16;
  box.unk10 = 0;
  box.unk16 = 1;

  if (gUnknown_03004FEC <= 9) {
    box.qUnkA = 9;
    box.unkE = 1;
    if (gUnknown_03004FEC == 0) {
      u8 next = blink + 1;
      UiDrawTextFade(&gUnknown_08658070[blink >> 3], &box);
      ((struct StageHud *)TASK_DATA(gCurTask))->noRingsBlink = next % 32u;
    } else {
      UiDrawTextFade((const char *)&hud->rings[2], &box);
    }
  } else if (gUnknown_03004FEC <= 99) {
    box.qUnkA = 5;
    box.unkE = 2;
    UiDrawTextFade((const char *)&hud->rings[1], &box);
  } else {
    box.qUnkA = 1;
    box.unkE = 3;
    UiDrawTextFade((const char *)&hud->rings[0], &box);
  }

  text += 0x10;
  box.unkC = -2;
  for (i = 0; i < 10; i++) {
    if (text[i] != 0x20) break;
  }

  if (gUnknown_03005030 != 0) {
    shown = 9 - i;
    box.unkE = shown;
    box.qUnkA = 81 - shown * 8;
    UiDrawTextFade((const char *)&text[i], &box);
  } else {
    box.unkE = 1;
    box.qUnkA = 73;
    UiDrawTextFade(gUnknown_08658074, &box);
  }

  text += 0x10;
  box.qUnkA = 25;
  box.unkC = 12;
  box.unkE = 7;
  UiDrawTextFade((const char *)text, &box);

  if (gGameMode == 0) {
    text += 0x10;
    box.qUnkA = 22;
    box.unkC = 143;
    box.unkE = 1;
    UiDrawTextFade((const char *)text, &box);
  }
}

/** CreateStageHud, 0x08054170: the HUD's task, with the time's two colons, then its pictures. */
void CreateStageHud(void) {
  struct Task *t = NULL;
  struct StageHud *hud;
  struct StageHudDigits *digits = NULL;

  t = TaskCreate(CODE(Task_StageHudMain), sizeof(struct StageHud), 0x2180, 0, NULL);
  hud = TASK_DATA(t);
  hud->unk40 = 0;
  hud = TASK_DATA(t);
  digits = &hud->digits;
  digits->unk1 = 42;
  digits->unk4 = 42;
#ifndef MATCHING
  // with the bugs fixed the blink of the rings' zero starts from its first frame, where the cartridge never sets it
  // and starts with whatever its memory held (game.js, the HUD made after the title card)
  if (sa_fixes_on()) {
    hud->noRingsBlink = 0;
  }
#endif

  UiGfxStackInit();
  LoadStageHudGfx();
}

/** LoadStageHudGfx, 0x08053888: the HUD's pictures go to video memory: two of the rings' and time's digits, the life
 *  counter of the character played, and the rings' picture. */
void LoadStageHudGfx(void) {
  struct Strc_80528AC gfx;

  gfx.uiGfxID = 0;
  gfx.unk2B = 0;
  gfx.tiles = gUiGraphics[0].tiles + 0x1C00;
  gfx.palette = gUiGraphics[0].palette;
  gfx.vramC = (u8 *)0x06010D40;
  gfx.tilesSize = 0x2C0;
  gfx.paletteSize = 32;
  gfx.unk28 = 6;
  gfx.unk2A = 13;
  gfx.unk0.unk4 = gUiGraphics[0].unk8;
  gfx.unk0.unk8 = gUiGraphics[0].unkC;
  gfx.unk0.unk9 = gUiGraphics[0].unk10;
  gfx.unk0.unkA = gUiGraphics[0].unk14;
  gfx.unk0.unkB = gUiGraphics[0].unk18;
  sub_80528AC(&gfx);

  gfx.uiGfxID = 0;
  gfx.unk2B = 0;
  gfx.tiles = gUiGraphics[0].tiles + 0x400;
  gfx.palette = gUiGraphics[0].palette;
  gfx.vramC = (u8 *)0x06010A80;
  gfx.tilesSize = 0x2C0;
  gfx.paletteSize = 32;
  gfx.unk28 = 6;
  gfx.unk2A = 9;
  gfx.unk0.unk4 = gUiGraphics[0].unk8;
  gfx.unk0.unk8 = gUiGraphics[0].unkC;
  gfx.unk0.unk9 = gUiGraphics[0].unk10;
  gfx.unk0.unkA = gUiGraphics[0].unk14;
  gfx.unk0.unkB = gUiGraphics[0].unk18;
  sub_80528AC(&gfx);

  gfx.uiGfxID = gSelectedCharacter + 1;
  gfx.unk2B = 1;
  gfx.tiles = gUiGraphics[gfx.uiGfxID].tiles;
  gfx.palette = gUiGraphics[gfx.uiGfxID].palette;
  gfx.tilesSize = 128;
  gfx.paletteSize = 32;
  gfx.unk28 = gSelectedCharacter;
  gfx.vramC = (u8 *)0x06010800;
  gfx.unk2A = 9;
  gfx.unk0.unk4 = gUiGraphics[gfx.uiGfxID].unk8;
  gfx.unk0.unk8 = gUiGraphics[gfx.uiGfxID].unkC;
  gfx.unk0.unk9 = gUiGraphics[gfx.uiGfxID].unk10;
  gfx.unk0.unkA = gUiGraphics[gfx.uiGfxID].unk14;
  gfx.unk0.unkB = gUiGraphics[gfx.uiGfxID].unk18;
  sub_80528AC(&gfx);

  gfx.uiGfxID = 5;
  gfx.unk2B = 3;
  gfx.tiles = gUiGraphics[5].tiles;
  gfx.palette = gUiGraphics[5].palette;
  gfx.tilesSize = 0x200;
  gfx.paletteSize = 32;
  gfx.unk28 = 6;
  gfx.vramC = (u8 *)0x06010880;
  gfx.unk2A = 9;
  gfx.unk0.unk4 = gUiGraphics[5].unk8;
  gfx.unk0.unk8 = gUiGraphics[5].unkC;
  gfx.unk0.unk9 = gUiGraphics[5].unk10;
  gfx.unk0.unkA = gUiGraphics[5].unk14;
  gfx.unk0.unkB = gUiGraphics[5].unk18;
  sub_80528AC(&gfx);
}
