// The item box: a monitor with its item's picture, solid to stand on, broken open by a player who attacks it, and
// knocked off a ledge from below.
#include "core.h"
#include "stage_objects.h"
#include "task.h"
#include "malloc.h"

s32 EntitySensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation,
                     s32 (*func)(s32 pos, s32 other, u32 layer, u8 *outRotation));
u32 sub_80096B0(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
u32 Coll_Player_Itembox(struct Sprite *s, s16 x, s16 y, struct StagePlayer *p);
void CreateDustCloud(s16 x, s16 y);
void *CreateRoomEvent(void);

// its sprite and its item's, and the tiles each takes
#define ANIM_ITEMBOX 705
#define ANIM_ITEMBOX_TYPE 706
#define TILES_ITEMBOX 16
#define TILES_ITEMBOX_TYPE 4
// the sound of a box broken open
#define SE_ITEM_BOX 167
// the items a box holds, as far as the code tells them apart
#define ITEM_ONE_UP 0
#define ITEM_MP_8 8
#define ITEM_MP_10 10
// the games a box behaves differently in
#define GAME_MODE_TIME_ATTACK 1
#define GAME_MODE_RACE 2
#define GAME_MODE_MULTI_PLAYER 3
#define GAME_MODE_TEAM_PLAY 5
// which console of a multiplayer game this is
#define SIO_ID ((REG_READ32(REG_SIOCNT) << 26) >> 30)

/** The item box's task: its entity, its sprite and its item's, how far it has fallen and how fast, whether it's
 *  falling, which item it holds, and the frames since it broke. */
struct ItemBox {
  /* 0x00 */ struct SpriteBase base;
  /* 0x0C */ struct Sprite s;
  /* 0x3C */ struct Sprite item;
  /* 0x6C */ s16 offsetY;
  /* 0x6E */ s16 speedY;
  /* 0x70 */ u8 falling;
  /* 0x71 */ u8 kind;
  /* 0x72 */ u8 frames;
};

/** Another console's player, as far as what it's doing. */
struct MultiplayerPlayerState {
  /* 0x00 */ u8 filler0[0x5C];
  /* 0x5C */ u32 unk5C;
};

/** What a console tells the others when a box breaks: which box, by its region and number. */
struct RoomEvent_ItemBoxBreak {
  /* 0x00 */ u8 type;
  /* 0x01 */ u8 x;
  /* 0x02 */ u8 y;
  /* 0x03 */ u8 id;
};
#define ROOMEVENT_TYPE_ITEMBOX_BREAK 2

// each item's picture, and the items a box shows in turn in a race and in a multiplayer game
extern const u8 gUnknown_080B84E0[];
extern const u8 gUnknown_080B84F0[8];
extern const u8 gUnknown_080B84F8[4];

void CreateEntity_ItemBox(struct MapEntity *me, u16 regionX, u16 regionY, u8 id);
void Task_ItemBoxMain(void);
void Task_Itembox2(void);
void Task_Itembox3(void);
void TaskDestructor_ItemBox(struct Task *t);

/** CreateEntity_ItemBox, 0x0801E5D8: the item box's task for its entity, its sprite where it is in the stage and its
 *  item's picture, the character's own face for an extra life. Time Attack has no extra lives, so none is made. */
void CreateEntity_ItemBox(struct MapEntity *me, u16 regionX, u16 regionY, u8 id) {
  struct Task *t;
  struct ItemBox *itembox;
  struct Sprite *s, *box;

  if (gGameMode == GAME_MODE_TIME_ATTACK && me->index == ITEM_ONE_UP) {
    SET_MAP_ENTITY_INITIALIZED(me);
    return;
  }

  t = TaskCreate(CODE(Task_ItemBoxMain), sizeof(struct ItemBox), 0x2000, 0, CODE(TaskDestructor_ItemBox));
  itembox = TASK_DATA(t);
  s = &itembox->s;

  itembox->base.regionX = regionX;
  itembox->base.regionY = regionY;
  itembox->base.me = me;
  itembox->base.meX = me->x;
  itembox->base.id = id;

  itembox->speedY = 0;
  itembox->offsetY = 0;
  itembox->falling = 0;
  itembox->kind = me->index;

  s->x = TO_WORLD_POS(me->x, regionX);
  s->y = TO_WORLD_POS(me->y, regionY);

  SET_MAP_ENTITY_INITIALIZED(me);

  s->graphics.dest = VramMalloc(TILES_ITEMBOX);
  s->oamFlags = SPRITE_OAM_ORDER(18);
  s->graphics.size = 0;
  s->graphics.anim = ANIM_ITEMBOX;
  s->variant = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->animSpeed = SPRITE_ANIM_SPEED_1;
  s->palId = 0;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);

  box = s;
  s = &itembox->item;
  DMA3_COPY16(box, s, sizeof(*s));
  s->graphics.dest = VramMalloc(TILES_ITEMBOX_TYPE);
  s->graphics.anim = ANIM_ITEMBOX_TYPE;
  s->variant = gUnknown_080B84E0[itembox->kind];

  if (itembox->kind == ITEM_ONE_UP) {
    s->variant += gSelectedCharacter;
  }

  s->graphics.size = 0;
  s->animCursor = 0;
  s->qAnimDelay = 0;
  s->prevVariant = 0xFF;
  s->palId = 0;
  s->oamFlags = SPRITE_OAM_ORDER(19);
  s->hitboxes[0].index = -1;
  s->frameFlags = SPRITE_PRIORITY(2);
  UpdateSpriteAnimation(s);
}

/** Task_ItemBoxMain, 0x0801E798: a frame of the item box. Knocked from below it falls until the ground is under it.
 *  It's solid for each player, unless something else holds them, and one who attacks it breaks it open: its sound,
 *  its dust, whoever stood on it in the air again, the others in a multiplayer game told, and its item's task from
 *  then on. A box another console broke breaks here too. Off the screen it goes. In a race or a multiplayer game its
 *  item changes with the stage's clock. */
void Task_ItemBoxMain(void) {
  bool32 otherBusy = FALSE;
  struct ItemBox *itembox = TASK_DATA(gCurTask);
  struct Sprite *s = &itembox->s;
  struct MapEntity *me = itembox->base.me;
  s16 worldX = TO_WORLD_POS(itembox->base.meX, itembox->base.regionX);
  s16 worldY = TO_WORLD_POS(itembox->base.me->y, itembox->base.regionY);
  s32 res;

  if (gGameMode > GAME_MODE_TIME_ATTACK && (s8)me->x == -3) {
    m4aSongNumStart(SE_ITEM_BOX);
    CreateDustCloud(worldX, worldY + itembox->offsetY);
    gCurTask->main = CODE(Task_Itembox3);
    itembox->falling = otherBusy;

    if (gStagePlayer.moveState & 8) {
      if (gStagePlayer.unk28 == (u32)s) {
        gStagePlayer.moveState &= ~8;
        gStagePlayer.moveState |= 2;
      }
    }
    return;
  }

  if (itembox->falling != 0) {
    itembox->offsetY += itembox->speedY >> 8;
    itembox->speedY += 40;

    res = EntitySensorCast(worldY + itembox->offsetY, worldX, 1, 8, NULL, CODE(GetTileHeightAndRotation));
    if (res < 0) {
      itembox->offsetY += res;
      itembox->falling = 0;
    }
  }

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y + itembox->offsetY;

  if (gGameMode == GAME_MODE_MULTI_PLAYER || gGameMode == GAME_MODE_TEAM_PLAY) {
#ifdef MATCHING
    // the same loop as below, with its jump back written out: the console's compiler keeps the table of players in
    // one register only when it isn't told this is a loop
    u8 i = 0;
    if (gMultiplayerPlayerTasks[0] != NULL) {
      struct Task **tasks = gMultiplayerPlayerTasks;
    next:
      if (i != SIO_ID) {
        struct MultiplayerPlayerState *mpp = TASK_DATA(tasks[i]);
        if (mpp->unk5C & 4) {
          otherBusy = TRUE;
        }
      }
      i++;
      if (i < 4 && tasks[i] != NULL) goto next;
    }
#else
    u8 i;
    for (i = 0; i < 4 && gMultiplayerPlayerTasks[i] != NULL; i++) {
      if (i != SIO_ID) {
        struct MultiplayerPlayerState *mpp = TASK_DATA(gMultiplayerPlayerTasks[i]);
        if (mpp->unk5C & 4) {
          otherBusy = TRUE;
        }
      }
    }
#endif
  }

  if (!(gStagePlayer.moveState & 0x400000) || otherBusy) {
    if ((s8)gUnknown_03005088 > 1) {
      sub_80096B0(s, worldX, worldY + itembox->offsetY, &gStagePartner);
    }

    if (((gStagePlayer.moveState & 8) && gStagePlayer.unk28 == (u32)s)
        || gStagePlayer.bodySprite->s.hitboxes[1].index == -1) {
      // a player who stands on it, or has no body to hit with, can only knock it from below
      if (sub_80096B0(s, worldX, worldY + itembox->offsetY, &gStagePlayer) & 0x10000) {
        itembox->speedY = -0x100;
        itembox->falling = 0xFF;
      }
    } else if ((res = Coll_Player_Itembox(s, worldX, worldY + itembox->offsetY, &gStagePlayer)) & 0x10000) {
      itembox->speedY = -0x100;
      itembox->falling = 0xFF;
    } else if (res & 0x28) {
      if ((gStagePlayer.moveState & 8) && gStagePlayer.unk28 == (u32)s) {
        gStagePlayer.moveState &= ~8;
        gStagePlayer.moveState &= ~0x20;
        gStagePlayer.moveState |= 2;
      }

      if ((gStagePartner.moveState & 8) && gStagePartner.unk28 == (u32)s) {
        gStagePartner.moveState &= ~8;
        gStagePartner.moveState &= ~0x20;
        gStagePartner.moveState |= 2;
      }

      m4aSongNumStart(SE_ITEM_BOX);
      CreateDustCloud(worldX, worldY + itembox->offsetY);

      gCurTask->main = CODE(Task_Itembox2);
      itembox->falling = 0;

      if (gGameMode > GAME_MODE_TIME_ATTACK) {
        struct RoomEvent_ItemBoxBreak *event = CreateRoomEvent();
        event->type = ROOMEVENT_TYPE_ITEMBOX_BREAK;
        event->x = itembox->base.regionX;
        event->y = itembox->base.regionY;
        event->id = itembox->base.id;
      }
      return;
    }
  }

  // off the screen: its fall counts for the top edge and not for the bottom one
  if (IS_OUT_OF_DISPLAY_RANGE(worldX, worldY)
      && ((u16)(s->x + 128) > 240 + 256 || s->y + 128 + itembox->offsetY < 0 || s->y > 160 + 128)) {
    SET_MAP_ENTITY_NOT_INITIALIZED(me, itembox->base.meX);
    TaskDestroy(gCurTask);
    return;
  }

  DisplaySprite(s);

  s = &itembox->item;

  if (gGameMode == GAME_MODE_RACE || gGameMode == GAME_MODE_MULTI_PLAYER) {
    if ((gUnknown_03005120 >> 5) & 1) {
      u32 kind = gUnknown_080B84F8[gUnknown_03005010 % 4u];
      itembox->kind = kind;

      if ((gCurrentLevel >> 1) == 5 && kind == ITEM_MP_8) {
        itembox->kind = ITEM_MP_10;
      }
    } else {
      itembox->kind = gUnknown_080B84F0[((gUnknown_03005120 >> 6) + me->index) % 8u];
    }

    s->variant = gUnknown_080B84E0[itembox->kind];
    UpdateSpriteAnimation(s);
  }

  s->x = worldX - gStageCamera.x;
  s->y = worldY - gStageCamera.y + itembox->offsetY;
  DisplaySprite(s);
}

/** TaskDestructor_ItemBox, 0x0801F134: the box gone, its tiles and its item's given back. */
void TaskDestructor_ItemBox(struct Task *t) {
  struct ItemBox *itembox = TASK_DATA(t);

  VramFree(itembox->s.graphics.dest);
  VramFree(itembox->item.graphics.dest);
}
