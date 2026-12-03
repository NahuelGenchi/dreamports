// A small program on the kit's host that only reads a disc, for the kit's test (both-ways.mjs): it opens the disc in a
// file as a program for a computer does (kit/c/host-disc.h), prints what the game is told of it, and writes the
// sectors of each run it's asked for, as the game's drive would read them, so the test can hold them to what the
// page's reader gives for the same file (kit/copy/disc.js), byte for byte.
//
//   disc-read <disc> <sectors.out> [<lba> <count>]...
//   disc-read <disc> <sectors.out> all
//
// With `all`, every sector of the disc is read, a few at a time, and written, for a broken file to be read to its end.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "host-disc.h"

// what the host calls to run a frame, which a program that runs no game has none of
void dp_step(uint32_t buttons) { (void)buttons; }

int main(int argc, char **argv) {
  int all = argc == 4 && !strcmp(argv[3], "all");
  if (argc < 3 || (argc % 2 == 0 && !all)) return 2;
  int found = kit_host_disc(argv[1]);
  printf("found: %d\n", found);
  if (kit_host_problem()) printf("problem: %s\n", kit_host_problem());
  if (found != 1) return 0;
  // the layout, as the game reads it (kit/c/disc.h)
  int cd = kit_disc_kind() == KIT_DISC_CD;
  printf("kind: %s\nsectors: %lu\nlayer break: %lu\n", cd ? "cd" : "dvd", (unsigned long)kit_disc_sectors(), (unsigned long)kit_disc_layer_break());
  static const char *const TYPES[] = { "audio", "mode1", "mode2" };
  for (int n = 1; n <= kit_disc_track_count(); n++) {
    const kit_track *t = kit_disc_track(n);
    printf("track: %d %s %lu %lu %lu\n", t->number, TYPES[t->type], (unsigned long)t->first, (unsigned long)t->pregap, (unsigned long)t->sectors);
  }
  FILE *out = fopen(argv[2], "wb");
  if (!out) return 1;
  size_t size = cd ? 2352 : 2048;
  if (all) {
    static uint8_t sectors[64 * 2352];
    uint32_t lba = 0, read = 0;
    while (lba < kit_disc_sectors() && (read = kit_host_disc_read(lba, 64, sectors)) > 0) {
      fwrite(sectors, size, read, out);
      lba += read;
      if (read < 64) break;
    }
    printf("read: 0 %lu\n", (unsigned long)lba);
  }
  for (int i = 3; i + 1 < argc; i += 2) {
    uint32_t lba = (uint32_t)strtoul(argv[i], NULL, 10), count = (uint32_t)strtoul(argv[i + 1], NULL, 10);
    uint8_t *sectors = malloc(count * size + 1);
    uint32_t read = kit_host_disc_read(lba, count, sectors);
    fwrite(sectors, size, read, out);
    printf("read: %lu %lu\n", (unsigned long)lba, (unsigned long)read);
    free(sectors);
  }
  fclose(out);
  if (kit_host_problem()) printf("problem: %s\n", kit_host_problem());
  kit_host_disc_close();
  return 0;
}
