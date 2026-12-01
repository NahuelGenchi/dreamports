// Twins of the functions of The Sims's boot program, SLUS_205.73, that the main menu is the first part to run, each
// named by its address in the comment above it, with every value it uses where the console keeps it, as
// games/the-sims/proof/addresses.json names them.

#include "ps2.h"

typedef unsigned int u32;
typedef short s16;

// a value handed out by its address, which no twin rewrites yet, named by where the original has it
extern const char value_003D01D8[];

/** 0x001034C8: an object's word at 96 set */
void set_at_96_001034C8(u32 *object, u32 value) { object[24] = value; }

/** 0x00103AE8: an object's word at 4 cleared, and the object given back */
u32 *clear_at_4_00103AE8(u32 *object) {
  object[1] = 0;
  return object;
}

/** 0x0010B668: an object's word at 72 set */
void set_at_72_0010B668(u32 *object, u32 value) { object[18] = value; }

/** 0x00114808: what it's given, given back */
u32 *itself_00114808(u32 *object) { return object; }

/** 0x00186770: an object's word at 1128 set to 1 */
void one_at_1128_00186770(u32 *object) { object[282] = 1; }

/** 0x00186780: an object's word at 1128 set to 2 */
void two_at_1128_00186780(u32 *object) { object[282] = 2; }

/** 0x00188680: nothing to do */
void nothing_00188680(void) {}

/** 0x001FA778: nothing to do */
void nothing_001FA778(void) {}

/** 0x001FB620: where the value at 0x003D01D8 is */
u32 where_001FB620(void) { return (u32)value_003D01D8; }

/** 0x002074D0: 0 */
int zero_002074D0(void) { return 0; }

/** 0x00207710: an object's first word */
int first_word_00207710(const int *object) { return object[0]; }

/** 0x00208080: an object's first word */
int first_word_00208080(const int *object) { return object[0]; }

/** 0x00213E18: an object's word at 24 set to 1 */
void one_at_24_00213E18(u32 *object) { object[6] = 1; }

/** 0x002266A0: the word at 28 of what an object's word at 24 points to */
int inner_at_28_002266A0(int **object) { return object[6][7]; }

/** 0x0023AE78: an object's 16 bits at 4, with their sign */
int short_at_4_0023AE78(const s16 *object) { return object[2]; }

/** 0x0023F888: 1 */
int one_0023F888(void) { return 1; }

/** 0x00240418: an object's word at 1056 */
int word_at_1056_00240418(const int *object) { return object[264]; }

/** 0x00240428: an object's word at 1636 */
int word_at_1636_00240428(const int *object) { return object[409]; }

/** 0x002404F8: an object's word at 8 */
int word_at_8_002404F8(const int *object) { return object[2]; }

/** 0x00240548: an object's word at 8 */
int word_at_8_00240548(const int *object) { return object[2]; }

/** 0x002405B8: an object's word at 8 */
int word_at_8_002405B8(const int *object) { return object[2]; }

/** 0x00249FC0: nothing to do */
void nothing_00249FC0(void) {}

/** 0x00249FD8: an object's word at 16 set to one less than the value it's given */
void one_less_at_16_00249FD8(int *object, int value) { object[4] = value - 1; }

/** 0x00250A98: where an object's part at 344 is */
u32 *part_at_344_00250A98(u32 *object) { return (u32 *)((char *)object + 344); }
