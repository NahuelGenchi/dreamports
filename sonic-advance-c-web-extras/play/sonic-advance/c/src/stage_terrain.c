// The level's collision: the tiles of its metatiles, how high the ground is in each, and the sensors that look for it, in
// C.
#include "stage_init.h"
#include "time.h"

int Div(int num, int denom);

// (for the console's time: a division by the BIOS's stub at 0x080997E4, its swi and its way back)
#ifdef MATCHING
#define TERRAIN_DIV_TIME(num, denom)
#else
#define TERRAIN_DIV_TIME(num, denom)                                                                       \
  do {                                                                                                     \
    if (gba_clock_swi(0x080997E4, 6, (u32)(num), (u32)(denom), 0, NULL) == 0) TIME(0x080997E6, 0x080997E6, BACK); \
  } while (0)
#endif

/** How high the ground is in a tile's column or row, and which way it turns: GetTileHeightAndRotation and its kin. */
typedef s32 (*SensorFunc)(s32 pos, s32 other, u32 layer, u8 *outRotation);

/** PlayerSensorCast, 0x0803FA40 to 0x0803FBEE: how far the ground is from a place along one direction, looking through
 *  up to three tiles with the height function it's given, and which way the ground turns where it's found. */
s32 PlayerSensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation, SensorFunc func) {
  u8 local[4];
  u8 *found;
  s32 result;
  s32 offset;

  if (outRotation == NULL) {
    outRotation = local;
  }
  found = &local[0];
  found++;

  result = CALL(func)(pos, other, layer, found);
  if (result == 0) {
    result = CALL(func)(pos + step, other, layer, found);
    if (result == 0) {
      offset = step * 2;
      result = CALL(func)(pos + offset, other, layer, found);
      if (result == 0) {
        if (step > 0) {
          s32 inTile = pos % 8u;
          result = 24;
          return result - inTile;
        } else {
          return (pos % 8u) + 17;
        }
      } else if (result == 8) {
        *outRotation = *found;
        if (step > 0) {
          return ~(pos % 8u) + 16;
        } else {
          return (pos % 8u) + 8;
        }
      } else {
        *outRotation = *found;
        if (result > 0) {
          result--;
          result -= pos % 8u;
          return result + 16;
        } else {
          return result + (pos % 8u) + 16;
        }
      }
    } else if (result == 8) {
      *outRotation = *found;
      if (step > 0) {
        return ~(pos % 8u) + 8;
      } else {
        return (pos % 8u) + 0;
      }
    } else {
      *outRotation = *found;
      if (result > 0) {
        result--;
        result -= pos % 8u;
        return result + 8;
      } else {
        return result + (pos % 8u) + 8;
      }
    }
  } else if (result == 8) {
    *outRotation = *found;
    offset = -step;
    result = CALL(func)(pos + offset, other, layer, found);
    if (result == 8) {
      *outRotation = *found;
      offset -= step;
      result = CALL(func)(pos + offset, other, layer, found);
      if (result == 8) {
        *outRotation = *found;
        if (step > 0) {
          return ~(pos % 8u) - 16;
        } else {
          return (pos % 8u) - 24;
        }
      } else if (result == 0) {
        if (step > 0) {
          s32 inTile = pos % 8u;
          result = -9;
          return result - inTile;
        } else {
          return (pos % 8u) - 16;
        }
      } else {
        *outRotation = *found;
        if (result > 0) {
          result--;
          result -= pos % 8u;
          return result - 16;
        } else {
          return result + (pos % 8u) - 16;
        }
      }
    } else if (result == 0) {
      if (step > 0) {
        return ~(pos % 8u) + 0;
      } else {
        return (pos % 8u) - 8;
      }
    } else {
      *outRotation = *found;
      if (result > 0) {
        result--;
        result -= pos % 8u;
        return result - 8;
      } else {
        return result + (pos % 8u) - 8;
      }
    }
  } else {
    *outRotation = *found;
    if (result <= 0) {
      return result + (pos % 8u);
    } else {
      return (--result) - (pos % 8u);
    }
  }
}

/** EntitySensorCast, 0x08040164: the same from one tile only, as an enemy that walks the ground asks: how far the
 *  ground is from a place along one direction, and which way it turns where it is found. */
s32 EntitySensorCast(s32 pos, s32 other, s32 layer, s32 step, u8 *outRotation, SensorFunc func) {
  u8 local[4];
  u8 *found;
  s32 result;
  s32 height;

  if (outRotation == NULL) {
    outRotation = local;
  }
  found = &local[0];
  found++;

  height = CALL(func)(pos, other, layer, found);
  if (height == 0) {
    if (step > 0) {
      result = 8 - (pos % 8u);
    } else {
      result = (pos % 8u) + 1;
    }
  } else if (height == 8) {
    *outRotation = *found;
    if (step > 0) {
      result = ~(pos % 8u);
    } else {
      result = -8 | pos;
    }
  } else {
    *outRotation = *found;
    if (height > 0) {
      height--;
      result = height - (pos % 8u);
    } else {
      result = height + (pos % 8u);
    }
  }

  return result;
}

/** GetMetatileId, 0x08040080: the tile of the level's collision at a place, in one of its two layers, through the
 *  metatile that holds it, keeping the last column and row worked out. */
u32 GetMetatileId(s32 x, s32 y, u32 layer) {
  const struct Collision *coll;
  s32 metaX, inY, inX;
  u32 meta, rowOffset, metaOffset;
  s32 tileOffset;
  const u8 *at;
#ifdef MATCHING
  // the original's compiler kept the tile, the row's numbers and the column's division in these registers
  register s32 tile asm("r4");
  register s32 rest asm("r1");
  register s32 metaY asm("r3");
  register s32 keptY asm("r5");
  register s32 keptX asm("r8");
#else
  s32 tile, rest, metaY, keptY, keptX;
#endif

  tile = x >> 3;
  TIME(0x08040080, 0x08040094, gStageColCacheX.tile == tile ? 0x08040097 : 0x080400A1, IW);
  if (gStageColCacheX.tile == tile) {
    TIME(0x08040096, 0x0804009A, 0x080400B9, IW, IW);
    inX = gStageColCacheX.mod12;
    metaX = gStageColCacheX.div12;
  } else {
    s32 div = Div(tile, 12);
    TIME(0x080400A0, 0x080400A6, 0x080997E5);
    TERRAIN_DIV_TIME(tile, 12);
    TIME(0x080400A8, 0x080400B6, 0x080400B9, IW, IW, IW);
    rest = tile - div * 12;
    gStageColCacheX.tile = tile;
    gStageColCacheX.div12 = div;
    gStageColCacheX.mod12 = rest;
    inX = gStageColCacheX.mod12;
    metaX = gStageColCacheX.div12;
  }
  keptX = metaX;

  tile = y >> 3;
  TIME(0x080400B8, 0x080400C2, gStageColCacheY.tile == tile ? 0x080400C5 : 0x080400D1, IW);
  if (gStageColCacheY.tile == tile) {
    TIME(0x080400C4, 0x080400C8, 0x080400EB, IW, IW);
    keptY = gStageColCacheY.mod12;
    metaY = gStageColCacheY.div12;
  } else {
    s32 div = Div(tile, 12);
    TIME(0x080400D0, 0x080400D6, 0x080997E5);
    TERRAIN_DIV_TIME(tile, 12);
    TIME(0x080400D8, 0x080400E8, 0x080400EB, IW, IW, IW);
    rest = tile - div * 12;
    metaY = div;
    gStageColCacheY.tile = tile;
    gStageColCacheY.div12 = metaY;
    gStageColCacheY.mod12 = rest;
    keptY = rest;
  }

  coll = gRefCollision;
  meta = coll->map[layer][metaY * coll->levelX + keptX];
  // the row in the metatile, 12 tiles long, and the column in it
  inY = (keptY << 3) + (keptY << 2) + inX;
#ifdef MATCHING
  asm("" ::"r"(keptY));
#endif
  // a metatile is 144 tiles of two bytes each
  rowOffset = meta * 256;
  metaOffset = meta * 32;
  tileOffset = inY * 2;
  at = (const u8 *)coll->metatiles;
  at += rowOffset;
  at += metaOffset;
  at += tileOffset;
  // (for the console's time: the collision's pointer, its width, which the mul multiplies by, its map's pointer and the
  // metatile's byte in it, the metatiles' pointer and the tile)
  TIME(0x080400EA, 0x08040126, BACK, IW, (u32)coll, (u32)coll->levelX, (u32)coll,
       (u32)&coll->map[layer][metaY * coll->levelX + keptX], (u32)coll, (u32)at);
  return *(const u16 *)at;
}

/** GetTileHeightAndRotation, 0x0803FF50: how high the ground is in the column of the tile at a place, and which way its
 *  surface turns, with the tile flipped as its metatile says, and the platforms one passes through left out when asked. */
s32 GetTileHeightAndRotation(s32 y, s32 x, u32 layerAndFlags, u8 *outRotation) {
  u32 tile, index;
  s32 column, height;
  u8 rotation;

  x = (x < 0) ? 0 : ((x > gRefCollision->pxWidth - 1) ? gRefCollision->pxWidth - 1 : x);
  y = (y < 0) ? 0 : ((y > gRefCollision->pxHeight - 1) ? gRefCollision->pxHeight - 1 : y);

  tile = GetMetatileId(x, y, layerAndFlags & 1);
  index = tile & 0x3FF;
  column = x & 7;
  if (tile & 0x400) {
    column = 7 - column;
  }

  // each column's height is the top half of a signed byte
  height = ((const s8 *)gRefCollision->heightMap)[(index << 3) + column];
  if ((height >>= 4) == -8) {
    height = 8;
  }

  if (layerAndFlags & 0x80) {
    if ((gRefCollision->flags[index >> 3] >> ((index & 7) * 2)) & 1) {
      height = 0;
    }
  }

  // upside down, a column's ground hangs from the tile's top
  if (tile & 0x800) {
    s32 flipped;
    if (height != 8 && height != 0) {
      flipped = height + 8;
      flipped = (height > 0) ? height - 8 : flipped;
    } else {
      flipped = height;
    }
    height = flipped;
  }

  rotation = gRefCollision->tileRotation[index];
  if (tile & 0x400) {
    rotation = -rotation;
  }

  if (tile & 0x800) {
    u8 upside;
    if (height != 0) {
      u32 turned = -0x80 - rotation;
      upside = turned;
    } else {
      upside = rotation;
    }
    rotation = upside;
  }

  *outRotation = rotation;
  return height;
}

/** GetTileWidthAndRotation, 0x0803FE10: how far the ground reaches into the row of the tile at a place, from its side,
 *  and which way its surface turns, with the tile flipped as its metatile says, and the platforms one passes through
 *  left out when asked. */
s32 GetTileWidthAndRotation(s32 x, s32 y, u32 layerAndFlags, u8 *outRotation) {
  u32 tile, index;
  s32 row, width;
  u8 rotation;

  x = (x < 0) ? 0 : ((x > gRefCollision->pxWidth - 1) ? gRefCollision->pxWidth - 1 : x);
  y = (y < 0) ? 0 : ((y > gRefCollision->pxHeight - 1) ? gRefCollision->pxHeight - 1 : y);

  tile = GetMetatileId(x, y, layerAndFlags & 1);
  index = tile & 0x3FF;
  row = y & 7;
  if (tile & 0x800) {
    row = 7 - row;
  }

  // each row's width is the bottom half of the byte, signed
  width = ((const s8 *)gRefCollision->heightMap)[(index << 3) + row] % 16u;
  if (width & 8) {
    width |= -16;
  }
  if (width == -8) {
    width = 8;
  }

  if (layerAndFlags & 0x80) {
    if ((gRefCollision->flags[index >> 3] >> ((index & 7) * 2)) & 1) {
      width = 0;
    }
  }

  // flipped sideways, a row's ground reaches in from the tile's other side
  if (tile & 0x400) {
    s32 flipped;
    if (width != 8 && width != 0) {
      flipped = width + 8;
      flipped = (width > 0) ? width - 8 : flipped;
    } else {
      flipped = width;
    }
    width = flipped;
  }

  rotation = gRefCollision->tileRotation[index];
  if (tile & 0x800) {
    u32 turned = -0x80 - rotation;
    rotation = turned;
  }

  if (tile & 0x400) {
    u8 sideways;
    if (width != 0) {
      u32 turned = -rotation;
      sideways = turned;
    } else {
      sideways = rotation;
    }
    rotation = sideways;
  }

  *outRotation = rotation;
  return width;
}
