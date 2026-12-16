// More twins of the functions of The Sims's boot program, SLUS_205.73, that the main menu is the first part to run:
// ones that find or set an entry of a table by its number or its key, and those that only hand one on, each named by
// its address in the comment above it, with every value it uses where the console keeps it, as
// games/the-sims/proof/addresses.json names them.

#include "ps2.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

// what these twins reach by its address, named by where the original has it
extern u32 value_003D0334, value_003D01A8;
extern u32 object_003891D0[];
extern const u32 table_00389400[];
extern const char table_003B8220[], table_003B81D8[];

// twins in the version's other files that these call
u32 bit_0032BC58(const u32 *object, u32 bit);

/** 0x0027A998: the word of a number in a chain of tables, each its first number at 8, how many it has at 4 and its words where 12 points, asking the table at 16 when the number isn't its own, and the next at 20 while the word is 0x80000000 */
u32 entry_of_0027A998(const u32 *table, int number) {
  for (;;) {
    int first = (int)table[2];
    u32 word;
    if (number < first || first + (int)table[1] - 1 < number) {
      word = entry_of_0027A998((const u32 *)table[4], number);
    } else {
      word = ((const u32 *)table[3])[number - first];
    }
    if (word != 0x80000000u) return word;
    table = (const u32 *)table[5];
  }
}

/** 0x0027AA28: the word of a number in a tree of tables set to a value, going to the table at 16 while the number isn't one's own, and 1 */
int set_entry_0027AA28(u32 *table, int number, u32 value) {
  for (;;) {
    int first = (int)table[2];
    if (number < first || first + (int)table[1] - 1 < number) {
      table = (u32 *)table[4];
      continue;
    }
    ((u32 *)table[3])[number - first] = value;
    return 1;
  }
}

/** 0x00276340: the word of a number in the tables at 0x003891D0 set to a value, and 1 */
int set_entry_00276340(u32 unused, int number, u32 value) {
  (void)unused;
  return set_entry_0027AA28(object_003891D0, number, value);
}

/** 0x002776A8: the word of a number in an object's tables at 24 */
u32 entry_at_24_002776A8(u8 *object, int number) {
  return entry_of_0027A998((const u32 *)(object + 24), number);
}

/** 0x0027E7E8: the word of a number in an object's tables at 24 */
u32 entry_at_24_0027E7E8(u8 *object, int number) {
  return entry_of_0027A998((const u32 *)(object + 24), number);
}

/** 0x0027EEA8: the word of a number in an object's tables at 648 */
u32 entry_at_648_0027EEA8(u8 *object, int number) {
  return entry_of_0027A998((const u32 *)(object + 648), number);
}

/** 0x0027B830: 1 when one of the 128 entries a run of words points to has a value as its word at 4, looking at the first 64 and then the next 64, or 0 */
int has_0027B830(const u32 *entries, u32 value) {
  int i = 0;
  const u32 *at = entries;
  do {
    const u32 *entry = (const u32 *)at[0];
    i++;
    if (entry != 0 && entry[1] == value) return 1;
    at++;
  } while (i < 64);
  entries += 64;
  i = 0;
  do {
    const u32 *entry = (const u32 *)entries[0];
    i++;
    if (entry != 0 && entry[1] == value) return 1;
    entries++;
  } while (i < 64);
  return 0;
}

/** 0x0027ACF8: 1 when the entries the object at 0x003D0334 points to at 84 have an object's first word, or 0 */
int has_0027ACF8(const u32 *object) {
  const u32 *keeper = (const u32 *)value_003D0334;
  return has_0027B830((const u32 *)keeper[21], object[0]);
}

/** 0x0027DB68: of the 8-byte entries from one place up to another, sorted by their first 16 bits, the one whose first 16 bits are a key, halving the run each time, or 0 */
u8 *find_0027DB68(u8 *first, u8 *end, u32 key) {
  int bytes = (int)(end - first);
  int count = bytes >> 3;
  u8 *middle;
  int left;
  key &= 0xFFFF;
  if (count <= 0) return 0;
  if (count == 1) return *(u16 *)first == key ? first : 0;
  middle = first + (((count + (int)((u32)bytes >> 31)) >> 1) << 3);
  left = (int)key - (int)*(u16 *)middle;
  if (left == 0) return middle;
  if (left > 0) return find_0027DB68(middle + 8, end, key);
  return find_0027DB68(first, middle, key);
}

/** 0x0027AC38: of the sorted entries the object at 0x003D01A8 keeps at 64, those at 4 as many as its 12 says, the one of a key, or 0 */
u8 *find_0027AC38(u32 unused, u32 key) {
  const u32 *keeper = (const u32 *)value_003D01A8;
  const u32 *list = (const u32 *)keeper[16];
  u8 *first = (u8 *)list[1];
  (void)unused;
  return find_0027DB68(first, first + (list[3] << 3), key & 0xFFFF);
}

/** 0x00117B38: 256 words, or 16 when an object's word at 48 isn't 0, copied from where its word at 24 points to the 1024 bytes of a number from 88 of another */
void copy_in_00117B38(u8 *to, const u32 *object, u32 number) {
  u32 count = object[12] == 0 ? 256 : 16;
  const u32 *from = (const u32 *)object[6];
  u32 *at = (u32 *)(to + (number << 10) + 88);
  u32 i;
  for (i = 0; i < count; i++) at[i] = from[i];
}

/** 0x00117B90: 256 words, or 16 when an object's word at 48 isn't 0, copied from the 1024 bytes of a number from 88 of another to where its word at 24 points */
void copy_out_00117B90(const u8 *from, const u32 *object, u32 number) {
  u32 count = object[12] == 0 ? 256 : 16;
  u32 *to = (u32 *)object[6];
  const u32 *at = (const u32 *)(from + (number << 10) + 88);
  u32 i;
  for (i = 0; i < count; i++) to[i] = at[i];
}

/** 0x002A0CB0: an object's word at 48 set to a value, and that of each object below it, those its word at 0 points to a list of, each entry its object at 0 and the next entry at 8 */
void set_all_at_48_002A0CB0(u32 *object, u32 value) {
  const u32 *entry = (const u32 *)object[0];
  object[12] = value;
  while (entry != 0) {
    if (entry[0] != 0) set_all_at_48_002A0CB0((u32 *)entry[0], value);
    entry = (const u32 *)entry[2];
  }
}

/** 0x0027FFC0: the second word of the first of the 22 pairs at 0x00389400 whose first is a key, or 0 */
u32 paired_0027FFC0(u32 key) {
  int i;
  for (i = 0; i < 22; i++) {
    if (table_00389400[i * 2] == key) return table_00389400[i * 2 + 1];
  }
  return 0;
}

/** 0x00283660: a sum of three products an object gives, each divided, kept to no more than its word at 80 */
int sum_at_most_00283660(const u32 *object) {
  const u32 *kind = (const u32 *)object[5];
  int first = (int)(kind[4] * (object[10] + 1));
  int second = (int)(kind[5] * (object[9] + 1));
  int third = (int)(kind[2] * object[391]);
  int sum = third / 100 + (first / 13 + second / 25);
  int most = (int)object[20];
  return most < sum ? most : sum;
}

/** 0x0032C758: a number of bits from a bit on, of the words an object's first word points to, the lowest bit first, or 0 for none */
u32 bits_0032C758(const u32 *object, int bit, u32 width) {
  const u32 *words;
  u32 end, shift, mask;
  int first, last;
  if (width == 0) return 0;
  end = (u32)bit + width;
  first = bit >> 5;
  last = (int)((end - 1) >> 5);
  shift = (u32)bit & 31;
  words = (const u32 *)object[0];
  if (first == last) {
    mask = (1u << (width & 31)) - 1;
    if (mask == 0) return words[first];
    return (words[first] >> shift) & mask;
  }
  mask = (1u << (end & 31)) - 1;
  return ((words[last] & mask) << ((0u - shift) & 31)) | (words[first] >> shift);
}

/** 0x0032C800: the 32 bits from a bit on, of the words an object's first word points to, as a float */
float float_bits_0032C800(const u32 *object, int bit) {
  union { u32 bits; float value; } got;
  got.bits = bits_0032C758(object, bit, 32);
  return got.value;
}

/** 0x0032C820: a number of bits from a bit on, of the words an object's first word points to, as a number with a sign in its last bit, or 0 for none */
int signed_bits_0032C820(const u32 *object, int bit, u32 width) {
  u32 below;
  if (width == 0) return 0;
  below = width - 1;
  if (bit_0032BC58(object, (u32)bit + below) != 0) {
    return (int)((0xFFFFFFFFu << (below & 31)) | bits_0032C758(object, bit, below));
  }
  return (int)bits_0032C758(object, bit, below);
}

/** 0x002A1D78: an object's words at 132, 136, 140 and 144 set by its word at 80, -1 or 0 one way and 1 or 2 another, turned about when its word at 92 or 88 is 2, and 0 */
int set_by_kind_002A1D78(u32 *object) {
  int kind = (int)object[20];
  if (kind < -1) return 0;
  if (kind <= 0) {
    object[35] = 1;
    object[33] = 16384;
    object[34] = 4096;
    if (object[23] == 2) {
      object[34] = 16384;
      object[36] = 0xFFFFFFFFu;
      object[33] = 4096;
    }
  } else if (kind < 3) {
    object[33] = 8192;
    object[34] = 0x8000;
    object[35] = 0;
    if (object[22] == 2) {
      object[34] = 8192;
      object[36] = 0xFFFFFFFFu;
      object[33] = 0x8000;
    }
  }
  return 0;
}

/** 0x0034C134: where a byte first is among a number of bytes from a place, looking 16 at a time while the place starts a quadword, or 0 */
u8 *find_byte_0034C134(u8 *at, u32 byte, u32 count) {
  byte &= 0xFF;
  if (count >= 16 && ((u32)at & 15) == 0) {
    for (;;) {
      int found = 0, i;
      for (i = 0; i < 16; i++) found |= at[i] == byte;
      if (found) break;
      count -= 16;
      at += 16;
      if (count < 16) break;
    }
  }
  while (count-- != 0) {
    if (*at == byte) return at;
    at++;
  }
  return 0;
}

/** 0x00318718: three floats, each times 127, as signed bytes, no more than 127 and -127 for any below -127 */
void to_bytes_00318718(const float *from, signed char *to) {
  int left = 2;
  do {
    float value = ee_mul(*from, 127.0f);
    left--;
    from++;
    if (ee_c_le(-127.0f, value)) *to = (signed char)ee_to_int(ee_min(value, 127.0f));
    else *to = -127;
    to++;
  } while (left >= 0);
}

/** 0x002C2F18: an object's float at 48 kept as the least of itself and, for each entry of a list from where a word points, each its next at 72, the sum of its four floats from 48, the first three times the object's floats from 12 */
void least_002C2F18(float *object, const u32 *list) {
  const u32 *entry = (const u32 *)list[0];
  float x;
  if (entry == 0) return;
  x = object[3];
  do {
    const float *at = (const float *)(entry + 12);
    float sum = ee_mul(at[0], x);
    float y = ee_mul(at[1], object[4]);
    float z = ee_mul(at[2], object[5]);
    sum = ee_add(ee_add(ee_add(sum, y), z), at[3]);
    if (ee_c_lt(sum, object[12])) object[12] = sum;
    entry = (const u32 *)entry[18];
  } while (entry != 0);
}

/** 0x002C2F88: an object's float at 48 set from that at 52, and kept as the least of itself and what the lists at 92 and 84 give */
void least_of_both_002C2F88(u8 *object) {
  *(float *)(object + 48) = *(float *)(object + 52);
  least_002C2F18((float *)object, (const u32 *)(object + 92));
  least_002C2F18((float *)object, (const u32 *)(object + 84));
}

/** 0x002C5FD0: the first of a list, each entry's next at 16, whose kinds where its word at 28 points have one of some bits, and whose box where its word at 24 points reaches a box's floats at 8 and 20, or 0 */
u32 *first_reaching_002C5FD0(u32 *entry, const float *box, u32 bits) {
  while (entry != 0) {
    if ((*(const u32 *)entry[7] & bits) != 0) {
      const float *other = (const float *)entry[6];
      if (ee_c_le(box[2], other[15]) && ee_c_le(other[12], box[5])) return entry;
    }
    entry = (u32 *)entry[4];
  }
  return 0;
}

/** 0x00318160: three floats, each a number of bits an object's byte at 31 says from a bit on, as a number with no sign, times its float from 92 and its float from 104 added, the bits one after another */
void three_from_bits_00318160(const u8 *object, int bit, float *to) {
  const float *times = (const float *)(object + 92);
  const float *plus = (const float *)(object + 104);
  int left = 2;
  do {
    u32 value = bits_0032C758((const u32 *)*(const u32 *)object, bit, (u32)(int)(signed char)object[31]);
    float number;
    left--;
    if ((int)value < 0) {
      number = ee_from_int((int)((value >> 1) | (value & 1)));
      number = ee_add(number, number);
    } else {
      number = ee_from_int((int)value);
    }
    *to = ee_add(ee_mul(number, *times), *plus);
    times++;
    plus++;
    to++;
    bit += (signed char)object[31];
  } while (left >= 0);
}

/** 0x00318040: of a run of entries, each as many bits as an object's short at 28 says, a total moved from its number at 8 to another number, each entry's bits at the byte at 30's count and 1 taken off or added, kept at 12 of where it goes, then a float of the next bits times its float at 36 at 16, and three floats of the bits after those */
void entry_from_bits_00318040(const u8 *object, int number, u8 *to) {
  int at = (int)*(const u32 *)(object + 8);
  int bit = (int)(*(const u32 *)(object + 4) + (u32)at * (u32)(int)*(const short *)(object + 28));
  u32 total = *(const u32 *)(object + 12);
  int value;
  while (number < at) {
    u32 got = bits_0032C758((const u32 *)*(const u32 *)object, bit, (u32)(int)(signed char)object[30]);
    at--;
    total -= got + 1;
    bit -= *(const short *)(object + 28);
  }
  if (at < number) {
    int left = number - at;
    do {
      u32 got;
      left--;
      bit += *(const short *)(object + 28);
      got = bits_0032C758((const u32 *)*(const u32 *)object, bit, (u32)(int)(signed char)object[30]);
      total += got + 1;
    } while (left != 0);
  }
  *(u32 *)(to + 12) = total;
  bit += (signed char)object[30];
  value = signed_bits_0032C820((const u32 *)*(const u32 *)object, bit, (u32)(int)(signed char)object[32]);
  *(float *)(to + 16) = ee_mul(*(const float *)(object + 36), ee_from_int(value));
  three_from_bits_00318160(object, bit + (signed char)object[32], (float *)to);
}

/** 0x002AB038: three floats copied from where a word points, or made from three shorts there when an object's word at 92 isn't 0, and where they went */
float *three_floats_002AB038(float *to, const u8 *object, const u32 *from) {
  if (*(const u32 *)(object + 92) != 0) {
    const short *shorts = (const short *)from[0];
    float z = ee_from_int(shorts[2]);
    float x = ee_from_int(shorts[0]);
    float y = ee_from_int(shorts[1]);
    to[2] = z;
    to[0] = x;
    to[1] = y;
  } else {
    const u32 *words = (const u32 *)from[0];
    u32 *at = (u32 *)to;
    at[0] = words[0];
    at[1] = words[1];
    at[2] = words[2];
  }
  return to;
}

/** 0x002AB0B0: three floats put where a word points, as shorts rounded half away from 0 when an object's word at 92 isn't 0, or as they are */
void three_floats_out_002AB0B0(const u8 *object, const u32 *at, const float *from) {
  if (*(const u32 *)(object + 92) != 0) {
    short *to = (short *)at[0];
    int left = 2;
    do {
      float value = *from;
      if (ee_c_lt(value, 0.0f)) value = ee_add(value, -0.5f);
      else value = ee_add(value, 0.5f);
      from++;
      left--;
      *to = (short)ee_to_int(value);
      to++;
    } while (left >= 0);
  } else {
    u8 *to = (u8 *)at[0];
    const u8 *bytes = (const u8 *)from;
    u8 first[8];
    u32 last;
    int i;
    for (i = 0; i < 8; i++) first[i] = bytes[i];
    last = *(const u32 *)(bytes + 8);
    for (i = 0; i < 8; i++) to[i] = first[i];
    *(u32 *)(to + 8) = last;
  }
}

// a float of the bits the original keeps it as
static float float_of(u32 bits) {
  union { u32 bits; float value; } made;
  made.bits = bits;
  return made.value;
}

/** 0x00340140: a float taken down to the whole number at or below it, as the C library's floorf */
float floor_00340140(float value) {
  union { u32 bits; float value; } got;
  int power;
  u32 below;
  got.value = value;
  power = (int)((got.bits >> 23) & 0xFF) - 127;
  if (power >= 23) {
    if (power == 128) return ee_add(value, value);
    return value;
  }
  if (power < 0) {
    if (ee_c_lt(0.0f, ee_add(value, float_of(0x7149F2CA)))) {
      if ((int)got.bits >= 0) got.bits = 0;
      else if ((got.bits & 0x7FFFFFFF) != 0) got.bits = 0xBF800000;
    }
    return float_of(got.bits);
  }
  below = (u32)((int)0x007FFFFF >> power);
  if ((got.bits & below) == 0) return value;
  if (ee_c_lt(0.0f, ee_add(value, float_of(0x7149F2CA)))) {
    if ((int)got.bits < 0) got.bits += (u32)((int)0x00800000 >> power);
    got.bits &= ~below;
  }
  return float_of(got.bits);
}

/** 0x002C7A98: a float taken down to the whole number at or below it */
float floor_002C7A98(float value) {
  return floor_00340140(value);
}

/** 0x00118CD8: a colour drawn over another as its top byte says, out of 255, its three bytes put where a place says and given back as a word */
u32 blend_00118CD8(u32 unused, u32 under, u32 over, u8 *to) {
  u32 alpha = over >> 24;
  u32 rest, red, green, blue;
  (void)unused;
  if (alpha == 0) {
    to[2] = (u8)(under >> 16);
    to[1] = (u8)(under >> 8);
    to[0] = (u8)under;
    return under;
  }
  rest = 255 - alpha;
  red = (alpha * (over & 0xFF) + rest * (under & 0xFF)) / 255;
  to[0] = (u8)red;
  green = (alpha * ((over & 0xFF00) >> 8) + rest * ((under & 0xFF00) >> 8)) / 255;
  to[1] = (u8)green;
  blue = (alpha * ((over & 0xFF0000) >> 16) + rest * ((under & 0xFF0000) >> 16)) / 255;
  to[2] = (u8)blue;
  return (red & 0xFF) + ((green & 0xFF) << 8) + ((blue & 0xFF) << 16);
}

// 1 or -1 by whether a word is 0
static int one_when_0(u32 word) { return word == 0 ? 1 : -1; }

/** 0x001F06A0: which of two values comes first, each its kind at 0: 1 when either's kind is below 2, then by kinds 4 and 2 and the words at 4, then the numbers at 8 and the 64 bits at 16, or 0 for the same */
int compare_001F06A0(const u32 *one, const u32 *other) {
  u32 kind = one[0], other_kind;
  if (kind < 2) return 1;
  other_kind = other[0];
  if (other_kind < 2) return 1;
  if (kind == 4) {
    if (other_kind == 4) return (int)(other[1] - one[1]);
    return one_when_0(one[1]);
  }
  if (other_kind == 4) return -one_when_0(other[1]);
  if (kind == 2) {
    if (other_kind == 2) return 0;
    return -one_when_0(other[1]);
  }
  if (other_kind == 2) return one_when_0(one[1]);
  if (one[1] != other[1]) return one_when_0(one[1]);
  if ((int)other[2] < (int)one[2]) return one_when_0(one[1]);
  if ((int)one[2] < (int)other[2]) return -one_when_0(one[1]);
  {
    unsigned long long mine = *(const unsigned long long *)(one + 4);
    unsigned long long theirs = *(const unsigned long long *)(other + 4);
    if (theirs < mine) return one_when_0(one[1]);
    if (mine < theirs) return -one_when_0(one[1]);
  }
  return 0;
}

// a float's bits
static u32 bits_of(float value) {
  union { u32 bits; float value; } got;
  got.value = value;
  return got.bits;
}

// three words of one place put in another, x then z then y, all read first
static void corner(u32 *to, const u32 *from, int x, int y, int z) {
  u32 cx = from[x], cy = from[y], cz = from[z];
  to[0] = cx;
  to[2] = cz;
  to[1] = cy;
}

/** 0x0032AE68: the eight corners of a box, its least x, y and z at 0 and its most at 12, one after another */
void corners_0032AE68(const u32 *box, u32 *to) {
  u32 x = box[0], y = box[1], z = box[2];
  to[0] = x;
  to[1] = y;
  to[2] = z;
  corner(to + 3, box, 0, 1, 5);
  corner(to + 6, box, 3, 1, 5);
  corner(to + 9, box, 3, 1, 2);
  corner(to + 12, box, 0, 4, 2);
  corner(to + 15, box, 0, 4, 5);
  corner(to + 18, box, 3, 4, 5);
  corner(to + 21, box, 3, 4, 2);
}

/** 0x00209B68: each 64-byte entry from one place up to another copied to a third, its word at 16 the kind at 0x003B81D8, and where the copies end */
u32 *copy_entries_00209B68(const u32 *from, const u32 *end, u32 *to) {
  while (from != end) {
    int i;
    u32 word;
    to[4] = (u32)table_003B8220;
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    word = from[3];
    to[4] = (u32)table_003B81D8;
    to[3] = word;
    for (i = 5; i < 8; i++) to[i] = from[i];
    for (i = 8; i < 16; i++) to[i] = from[i];
    from += 16;
    to += 16;
  }
  return to;
}

/** 0x001F0AB8: a float made from a number kept as its kind, sign, power and 32 bits: kinds below 2 none, 2 zero, 4 the largest, and the rest rounded to 23 bits */
float float_of_001F0AB8(const u32 *number) {
  u32 kind = number[0];
  u32 sign = number[1];
  u32 bits = number[3];
  u32 power = 0;
  if (kind < 2) {
    power = 255;
    bits |= 0x100000;
  } else if (kind == 4) {
    power = 255;
    bits = 0;
  } else if (kind == 2) {
    bits = 0;
  } else if (bits != 0) {
    int exponent = (int)number[2];
    if (exponent < -126) {
      int down = -126 - exponent;
      bits >>= down & 31;
      if (down >= 26) bits = 0;
      bits >>= 7;
    } else if (exponent >= 128) {
      power = 255;
      bits = 0;
    } else {
      power = (u32)(exponent + 127);
      if ((bits & 0x7F) != 64) bits += 63;
      else if ((bits & 0x80) != 0) bits += 64;
      if ((int)bits >= 0) {
        bits >>= 7;
      } else {
        bits >>= 1;
        power++;
        bits >>= 7;
      }
    }
  }
  return float_of(sign << 31 | (power & 0xFF) << 23 | (bits & 0x007FFFFF));
}

/** 0x001F1628: a float made from a kind, sign, power and 32 bits */
float float_of_001F1628(u32 kind, u32 sign, u32 power, u32 bits) {
  u32 number[4];
  number[0] = kind;
  number[1] = sign;
  number[2] = power;
  number[3] = bits;
  return float_of_001F0AB8(number);
}

/** 0x003425E8: the sine of a float near 0, with what's left of it as a second float when a number isn't 0, as the C library's __kernel_sinf */
float sine_near_003425E8(float x, float left, int with_left) {
  float z, v, r;
  if ((int)(bits_of(x) & 0x7FFFFFFF) <= 0x31FFFFFF && ee_to_int(x) == 0) return x;
  z = ee_mul(x, x);
  v = ee_mul(z, x);
  r = ee_add(ee_mul(z, float_of(0x2F2EC9D3)), float_of(0xB2D72F34));
  r = ee_add(ee_mul(z, r), float_of(0x3638EF1B));
  r = ee_add(ee_mul(z, r), float_of(0xB9500D01));
  r = ee_add(ee_mul(z, r), float_of(0x3C088889));
  if (with_left == 0) {
    return ee_add(x, ee_mul(v, ee_add(ee_mul(z, r), float_of(0xBE2AAAAB))));
  }
  {
    float vr = ee_mul(v, r);
    float half = ee_mul(left, float_of(0x3F000000));
    float vs = ee_mul(v, float_of(0xBE2AAAAB));
    float sum = ee_sub(ee_sub(ee_mul(z, ee_sub(half, vr)), left), vs);
    return ee_sub(x, sum);
  }
}
