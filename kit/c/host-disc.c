// The player's disc from a file, on a computer (host-disc.h): what kit/copy/disc.js and kit/copy/cd.js are to the page,
// carried into C for an ISO, a BIN, and a .cue with the files beside it, so the game is given the same sectors, byte
// for byte, as in the browser. A CHD and a CSO aren't read here yet. It's built only for a computer, and only for a
// console whose games come on discs.
//
// The game's side is disc.c, unchanged: it says which sectors it wants, pauses partway through its frame when it can't
// go on without them, and is given them here, where the page would fetch them.

// the system's own calls for a file bigger than 2 GB, which plain C11 leaves out
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#endif

#include "host-disc.h"
#include "host.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// what the page calls, by name (disc.c)
void dp_disc(int disc_kind, uint32_t count, uint32_t second_layer);
void dp_disc_track(int number, int type, uint32_t first, uint32_t pregap, uint32_t count);
uint32_t dp_disc_wanted(void);
uint32_t dp_disc_wanted_lba(void);
uint8_t *dp_disc_buffer(void);
void dp_disc_have(void);

// --- a CD's sectors as its drive reads them (kit/copy/cd.js) -------------------------------------------------------

#define RAW 2352
#define DATA 2048
// how many sectors a disc's first track starts after 00:00:00: two seconds' worth
#define LEAD 150
// how many sectors a single-layer DVD holds: a disc with more has two layers
#define DVD_LAYER 2295104u

static const uint8_t SYNC[12] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00 };
static uint8_t bcd(uint32_t n) { return (uint8_t)((n / 10) << 4 | n % 10); }
// a sector's address as minutes, seconds and frames, 75 frames a second, in BCD as its header holds it
static void msf(uint32_t lba, uint8_t *to) {
  uint32_t at = lba + LEAD;
  to[0] = bcd(at / 4500);
  to[1] = bcd(at / 75 % 60);
  to[2] = bcd(at % 75);
}

// the EDC's table, a CRC of 32 bits with its polynomial reversed, and the ECC's two, sums in the field of 256 the code
// works in, made the first time one is needed
static uint32_t EDC[256];
static uint8_t ECC_F[256], ECC_B[256];
static int tables_made;
static void make_tables(void) {
  if (tables_made) return;
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t edc = i;
    for (int bit = 0; bit < 8; bit++) edc = (edc >> 1) ^ (edc & 1 ? 0xD8018001u : 0);
    EDC[i] = edc;
    uint32_t j = (i << 1) ^ (i & 0x80 ? 0x11D : 0);
    ECC_F[i] = (uint8_t)j;
    ECC_B[(i ^ j) & 0xFF] = (uint8_t)i;
  }
  tables_made = 1;
}
static void put_edc(uint8_t *sector, int from, int to, int at) {
  uint32_t edc = 0;
  for (int i = from; i < to; i++) edc = (edc >> 8) ^ EDC[(edc ^ sector[i]) & 0xFF];
  sector[at] = (uint8_t)edc;
  sector[at + 1] = (uint8_t)(edc >> 8);
  sector[at + 2] = (uint8_t)(edc >> 16);
  sector[at + 3] = (uint8_t)(edc >> 24);
}
// one layer of ECC over the 2340 bytes after the sync, into `at`: P is 86 columns of 24, Q 52 diagonals of 43
static void ecc_layer(uint8_t *sector, int majors, int minors, int major_step, int minor_step, int at) {
  int size = majors * minors;
  for (int major = 0; major < majors; major++) {
    int index = (major >> 1) * major_step + (major & 1);
    uint8_t a = 0, b = 0;
    for (int minor = 0; minor < minors; minor++) {
      uint8_t byte = sector[12 + index];
      index += minor_step;
      if (index >= size) index -= size;
      a ^= byte;
      b ^= byte;
      a = ECC_F[a];
    }
    a = ECC_B[ECC_F[a] ^ b];
    sector[at + major] = a;
    sector[at + major + majors] = a ^ b;
  }
}
static void put_ecc(uint8_t *sector) {
  ecc_layer(sector, 86, 24, 2, 86, 0x81C);
  ecc_layer(sector, 52, 43, 86, 88, 0x8C8);
}
// Makes the parts of data sector `lba` that a copy keeping only its data leaves out: its sync, its header, a Mode 2
// sector's subheader, twice, its EDC and its ECC. The data is already in place: from byte 16 in Mode 1, from byte 24
// in Mode 2. `form` is 1 or 2, for Mode 2.
static void make_sector(uint8_t *s, uint32_t lba, int mode, int form) {
  make_tables();
  memcpy(s, SYNC, 12);
  msf(lba, s + 12);
  s[15] = (uint8_t)mode;
  if (mode == 1) {
    put_edc(s, 0, 0x810, 0x810);
    memset(s + 0x814, 0, 8);
    put_ecc(s);
    return;
  }
  // data of Form 1, or of Form 2
  const uint8_t subheader[4] = { 0, 0, (uint8_t)(form == 2 ? 0x28 : 0x08), 0 };
  memcpy(s + 16, subheader, 4);
  memcpy(s + 20, subheader, 4);
  if (form == 2) {
    put_edc(s, 16, 0x92C, 0x92C);
    return;
  }
  put_edc(s, 16, 0x818, 0x818);
  // Mode 2's ECC is worked out with the header as zeros, as the header isn't part of what it guards
  uint8_t header[4];
  memcpy(header, s + 12, 4);
  memset(s + 12, 0, 4);
  put_ecc(s);
  memcpy(s + 12, header, 4);
}

// --- the disc's files ----------------------------------------------------------------------------------------------

#define PATH_MOST 4096
#define FILES_MOST 99
#define TRACKS_MOST 99

typedef struct {
  FILE *file;
  uint64_t size;
} disc_file;

// `count` sectors from `lba`, kept `size` bytes each in a file from byte `at`
typedef struct {
  uint32_t lba, count, size;
  int file, swap, type;
  uint64_t at;
} extent;

static struct {
  int open, kind;
  uint32_t sectors, layer_break;
  kit_track tracks[TRACKS_MOST];
  extent extents[TRACKS_MOST];
  int track_count, extent_count;
  disc_file files[FILES_MOST];
  int file_count;
} disc;

static int went_wrong(const char *what, const char *path, int reason) {
  kit_host_said(what, path, reason);
  return -1;
}

static int seek_to(FILE *file, uint64_t at) {
#if defined(_WIN32)
  return _fseeki64(file, (long long)at, SEEK_SET) == 0;
#else
  return fseeko(file, (off_t)at, SEEK_SET) == 0;
#endif
}
// the file at `path`, kept open, and which of the disc's it is, or -1
static int open_file(const char *path) {
  if (disc.file_count == FILES_MOST) return went_wrong("The disc has more files than a disc has tracks", path, 0);
  FILE *file = fopen(path, "rb");
  if (!file) return went_wrong("Can't read the disc", path, errno);
  long long size = -1;
#if defined(_WIN32)
  if (_fseeki64(file, 0, SEEK_END) == 0) size = _ftelli64(file);
#else
  if (fseeko(file, 0, SEEK_END) == 0) size = (long long)ftello(file);
#endif
  if (size < 0) {
    int reason = errno;
    fclose(file);
    return went_wrong("Can't tell how big the disc's file is", path, reason);
  }
  disc.files[disc.file_count].file = file;
  disc.files[disc.file_count].size = (uint64_t)size;
  return disc.file_count++;
}
// `length` bytes of a file from byte `at`, with zeros for what's past its end, as the page's reader gives fewer there.
// 0 when the file can't be read.
static int read_at(int which, uint64_t at, uint8_t *to, size_t length) {
  disc_file *f = &disc.files[which];
  memset(to, 0, length);
  if (at >= f->size) return 1;
  size_t there = f->size - at < length ? (size_t)(f->size - at) : length;
  if (!seek_to(f->file, at)) return 0;
  return fread(to, 1, there, f->file) == there;
}

void kit_host_disc_close(void) {
  for (int i = 0; i < disc.file_count; i++) fclose(disc.files[i].file);
  memset(&disc, 0, sizeof disc);
}

static void add_track(int number, int type, uint32_t start, uint32_t pregap, uint32_t count) {
  kit_track *t = &disc.tracks[disc.track_count++];
  t->number = (uint8_t)number;
  t->type = (uint8_t)type;
  t->first = start + pregap;
  t->pregap = pregap;
  t->sectors = count;
}
static void add_extent(uint32_t lba, uint32_t count, uint32_t size, int file, uint64_t at, int swap, int type) {
  extent *e = &disc.extents[disc.extent_count++];
  e->lba = lba;
  e->count = count;
  e->size = size;
  e->file = file;
  e->at = at;
  e->swap = swap;
  e->type = type;
}
// a CD is as long as its last track's end, its lead-out
static void cd_done(void) {
  const kit_track *last = &disc.tracks[disc.track_count - 1];
  disc.kind = KIT_DISC_CD;
  disc.sectors = last->first + last->sectors;
  disc.layer_break = 0;
}

static int has(const uint8_t *bytes, size_t size, size_t at, const char *words) {
  size_t n = strlen(words);
  return at + n <= size && memcmp(bytes + at, words, n) == 0;
}

// --- an ISO, or a BIN ----------------------------------------------------------------------------------------------

// a disc in 2048-byte sectors: a CD kept as its data only, or a DVD
static int sector_disc(int file, const char *path) {
  uint64_t count = disc.files[file].size / DATA;
  if (count > 0xFFFFFFFFu) return went_wrong("The disc has more sectors than a disc can", path, 0);
  uint32_t sectors = (uint32_t)count;
  uint8_t volume[DATA], sector[DATA];
  if (!read_at(file, 16 * (uint64_t)DATA, volume, DATA)) return went_wrong("Can't read the disc's volume", path, errno);
  // whose disc it is, with the spaces before it left out
  const uint8_t *system = volume + 8;
  size_t length = 32;
  while (length && (*system == ' ' || (*system >= '\t' && *system <= '\r'))) system++, length--;
  // a DVD has the UDF's marks after its volume, as every PlayStation 2 DVD does; a UMD is read as a DVD is
  int dvd = sectors > 400000 || has(system, length, 0, "PSP");
  for (uint32_t lba = 17; !dvd && lba < 32; lba++) {
    if (!read_at(file, lba * (uint64_t)DATA, sector, DATA)) return went_wrong("Can't read the disc's volume", path, errno);
    if (has(sector, DATA, 1, "BEA01") || has(sector, DATA, 1, "NSR0")) dvd = 1;
    else if (!has(sector, DATA, 1, "CD001") && !has(sector, DATA, 1, "TEA01") && !has(sector, DATA, 1, "BOOT2") && !has(sector, DATA, 1, "CDW02")) break;
  }
  if (!dvd) {
    // a CD kept as its data only: a PlayStation's in Mode 2 Form 1, any other in Mode 1
    int type = has(system, length, 0, "PLAYSTATION") ? KIT_TRACK_MODE2 : KIT_TRACK_MODE1;
    add_track(1, type, 0, 0, sectors);
    add_extent(0, sectors, DATA, file, 0, 0, type);
    cd_done();
    return 1;
  }
  // two layers: the first's volume ends where the second's volume descriptor is, 16 sectors on
  uint32_t layer_break = 0;
  if (sectors > DVD_LAYER) {
    uint32_t volume_sectors = (uint32_t)volume[80] | (uint32_t)volume[81] << 8 | (uint32_t)volume[82] << 16 | (uint32_t)volume[83] << 24;
    if (volume_sectors > 16 && volume_sectors < sectors) {
      if (!read_at(file, (uint64_t)volume_sectors * DATA, sector, DATA)) return went_wrong("Can't read the disc's second layer", path, errno);
      if (has(sector, DATA, 1, "CD001")) layer_break = volume_sectors - 16;
    }
  }
  disc.kind = KIT_DISC_DVD;
  disc.sectors = sectors;
  disc.layer_break = layer_break;
  add_track(1, KIT_TRACK_MODE1, 0, 0, sectors);
  add_extent(0, sectors, DATA, file, 0, 0, KIT_TRACK_MODE1);
  return 1;
}

// --- a .cue and the files it names ---------------------------------------------------------------------------------

// the sectors of a .cue's kinds of track, as its file keeps them, and what kind of track each is
static const struct { const char *name; uint32_t size; int type; } CUE_TRACKS[] = {
  { "MODE1/2048", 2048, KIT_TRACK_MODE1 }, { "MODE1/2352", 2352, KIT_TRACK_MODE1 }, { "MODE2/2048", 2048, KIT_TRACK_MODE2 }, { "MODE2/2324", 2324, KIT_TRACK_MODE2 },
  { "MODE2/2336", 2336, KIT_TRACK_MODE2 }, { "MODE2/2352", 2352, KIT_TRACK_MODE2 }, { "CDI/2336", 2336, KIT_TRACK_MODE2 }, { "CDI/2352", 2352, KIT_TRACK_MODE2 }, { "AUDIO", 2352, KIT_TRACK_AUDIO },
};
// a .cue's own picture of the disc before its files are measured
typedef struct {
  int number, type, has0, has1;
  uint32_t size, index0, index1, pregap, postgap;
} cue_track;
typedef struct {
  char name[PATH_MOST];
  int swap, first, count;
} cue_file;

static int is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
static char upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
// whether `word`, `length` long, is `name` whatever its capitals
static int is_word(const char *word, size_t length, const char *name) {
  if (strlen(name) != length) return 0;
  for (size_t i = 0; i < length; i++) if (upper(word[i]) != name[i]) return 0;
  return 1;
}
// a time as a .cue writes it, minutes:seconds:frames, as sectors
static uint32_t cue_time(const char *words) {
  uint32_t part[3] = { 0, 0, 0 };
  for (int i = 0; i < 3; i++) {
    while (*words >= '0' && *words <= '9') part[i] = part[i] * 10 + (uint32_t)(*words++ - '0');
    if (*words == ':') words++;
  }
  return (part[0] * 60 + part[1]) * 75 + part[2];
}
// the start of the next word, and its length
static const char *word_at(const char *at, size_t *length) {
  while (is_space(*at)) at++;
  const char *end = at;
  while (*end && !is_space(*end)) end++;
  *length = (size_t)(end - at);
  return at;
}

// Whether a .cue may name this file: one beside it or in a folder beside it, by a path that never leaves the .cue's
// own folder. A .cue is a file a player was given, and what it names is opened and read, so a path from the top of the
// computer, one that climbs out with "..", or one with a drive's letter is refused, whatever it would have reached.
static int stays_beside(const char *name) {
  if (!name[0] || name[0] == '/' || name[0] == '\\') return 0;
  for (const char *part = name; *part;) {
    const char *end = part;
    while (*end && *end != '/' && *end != '\\') end++;
    if (end - part == 2 && part[0] == '.' && part[1] == '.') return 0;
    // a colon is a drive's letter, or another stream of a file, or a device, on Windows
    for (const char *c = part; c < end; c++) if (*c == ':') return 0;
    part = *end ? end + 1 : end;
  }
  return 1;
}

// whether these bytes, a file's first, are a .cue's words
static int looks_like_cue(const uint8_t *head, size_t size) {
  if (size > 4096) size = 4096;
  int file = 0, track = 0;
  for (size_t i = 0; i < size; i++) if (head[i] <= 0x08 || (head[i] >= 0x0E && head[i] <= 0x1F)) return 0;
  for (size_t at = 0; at < size;) {
    size_t end = at;
    while (end < size && head[end] != '\n' && head[end] != '\r') end++;
    size_t word = at;
    while (word < end && is_space((char)head[word])) word++;
    size_t stop = word;
    while (stop < end && !is_space((char)head[stop])) stop++;
    // FILE and then something, TRACK and then a number
    if (stop < end && is_word((const char *)head + word, stop - word, "FILE")) file = 1;
    if (stop < end && is_word((const char *)head + word, stop - word, "TRACK")) {
      while (stop < end && is_space((char)head[stop])) stop++;
      if (stop < end && head[stop] >= '0' && head[stop] <= '9') track = 1;
    }
    at = end + 1;
  }
  return file && track;
}

static int cue_disc(const char *path, int cue) {
  uint64_t size = disc.files[cue].size;
  size_t length = size > 0x100000 ? 0x100000 : (size_t)size;
  char *words = malloc(length + 1);
  cue_file *files = calloc(FILES_MOST, sizeof *files);
  cue_track *tracks = calloc(TRACKS_MOST, sizeof *tracks);
  int file_count = 0, track_count = 0, result = -1;
  cue_file *file = NULL;
  cue_track *current = NULL;
  if (!words || !files || !tracks) {
    went_wrong("There's no memory to read the .cue", path, 0);
    goto done;
  }
  if (!read_at(cue, 0, (uint8_t *)words, length)) {
    went_wrong("Can't read the .cue", path, errno);
    goto done;
  }
  words[length] = 0;
  // a zero in the middle would end it early: a .cue is words, and looks_like_cue found none in its first
  for (size_t i = 0; i < length; i++) if (!words[i]) words[i] = ' ';

  for (char *line = words; line && *line;) {
    char *end = line;
    while (*end && *end != '\n') end++;
    char *next = *end ? end + 1 : NULL;
    if (end > line && end[-1] == '\r') end--;
    *end = 0;
    size_t command_length;
    const char *command = word_at(line, &command_length), *rest = command + command_length;
    while (is_space(*rest)) rest++;
    if (is_word(command, command_length, "FILE")) {
      // its name, in quotes or one word, and how its bytes are kept
      const char *name = rest, *name_end;
      if (*name == '"') {
        name_end = strchr(++name, '"');
        if (!name_end) name_end = name + strlen(name);
        rest = *name_end ? name_end + 1 : name_end;
      } else {
        size_t n;
        name = word_at(rest, &n);
        name_end = name + n;
        rest = name_end;
      }
      size_t kind_length;
      const char *kind = word_at(rest, &kind_length);
      int motorola = is_word(kind, kind_length, "MOTOROLA");
      if (kind_length && !motorola && !is_word(kind, kind_length, "BINARY")) {
        went_wrong("The .cue keeps a track as a kind of file that isn't read here, where a BIN of it can be", path, 0);
        goto done;
      }
      if (file_count == FILES_MOST || (size_t)(name_end - name) >= PATH_MOST) {
        went_wrong("The .cue names more files, or a longer one, than can be read", path, 0);
        goto done;
      }
      file = &files[file_count++];
      memcpy(file->name, name, (size_t)(name_end - name));
      file->name[name_end - name] = 0;
      file->swap = motorola;
      file->first = track_count;
      file->count = 0;
    } else if (is_word(command, command_length, "TRACK")) {
      size_t number_length, mode_length;
      const char *number = word_at(rest, &number_length), *mode = word_at(number + number_length, &mode_length);
      int kind = -1;
      for (size_t i = 0; i < sizeof CUE_TRACKS / sizeof *CUE_TRACKS; i++) if (is_word(mode, mode_length, CUE_TRACKS[i].name)) kind = (int)i;
      if (kind < 0) {
        went_wrong("The .cue has a track of a kind that isn't read here", path, 0);
        goto done;
      }
      if (!file) {
        went_wrong("The .cue names a track before its file", path, 0);
        goto done;
      }
      if (track_count == TRACKS_MOST) {
        went_wrong("The .cue has more tracks than a disc can", path, 0);
        goto done;
      }
      current = &tracks[track_count++];
      memset(current, 0, sizeof *current);
      current->number = atoi(number);
      current->size = CUE_TRACKS[kind].size;
      current->type = CUE_TRACKS[kind].type;
      file->count++;
    } else if (is_word(command, command_length, "INDEX") && current) {
      size_t n_length, at_length;
      const char *n = word_at(rest, &n_length), *at = word_at(n + n_length, &at_length);
      int index = atoi(n);
      if (index == 0) current->has0 = 1, current->index0 = cue_time(at);
      else if (index == 1) current->has1 = 1, current->index1 = cue_time(at);
    } else if (is_word(command, command_length, "PREGAP") && current) current->pregap = cue_time(rest);
    else if (is_word(command, command_length, "POSTGAP") && current) current->postgap = cue_time(rest);
    line = next;
  }
  if (!track_count) {
    result = 0;
    goto done;
  }

  // the .cue's own folder, with its last slash, which every file it names is beside
  size_t folder_length = strlen(path);
  while (folder_length && path[folder_length - 1] != '/' && path[folder_length - 1] != '\\') folder_length--;
  if (folder_length >= PATH_MOST) {
    went_wrong("The .cue's path is too long", path, 0);
    goto done;
  }
  // each file's tracks follow one another in it, each from its first index, and the files follow one another on the disc
  uint32_t lba = 0;
  for (int which = 0; which < file_count; which++) {
    cue_file *f = &files[which];
    if (!stays_beside(f->name)) {
      went_wrong("The .cue names a file that isn't beside it, which is never opened", f->name, 0);
      goto done;
    }
    static char beside[PATH_MOST * 2];
    snprintf(beside, sizeof beside, "%.*s%s", (int)folder_length, path, f->name);
    // a .cue whose files have moved isn't a disc any more
    int source = open_file(beside);
    if (source < 0) goto done;
    uint64_t byte = 0;
    for (int i = 0; i < f->count; i++) {
      cue_track *t = &tracks[f->first + i], *after = i + 1 < f->count ? t + 1 : NULL;
      uint32_t starts_at = t->has0 ? t->index0 : t->has1 ? t->index1 : 0;
      uint32_t after_at = after ? (after->has0 ? after->index0 : after->has1 ? after->index1 : 0) : 0;
      uint64_t kept = after ? (after_at >= starts_at ? after_at - starts_at : 0) : (disc.files[source].size > byte ? (disc.files[source].size - byte) / t->size : 0);
      uint32_t stored_pregap = (t->has1 ? t->index1 : starts_at) - starts_at;
      if (kept > 0xFFFFFFFFu || kept < stored_pregap) {
        went_wrong("The .cue's tracks don't fit its file", f->name, 0);
        goto done;
      }
      // a pregap the .cue says is there that the file doesn't keep comes first, as silence or empty sectors
      uint32_t start = lba;
      lba += t->pregap;
      // what's after a track's last sector up to the next is its own, as a postgap is
      add_track(t->number, t->type, start, t->pregap + stored_pregap, (uint32_t)kept - stored_pregap + t->postgap);
      add_extent(lba, (uint32_t)kept, t->size, source, byte, f->swap, t->type);
      byte += kept * t->size;
      lba += (uint32_t)kept + t->postgap;
    }
  }
  cd_done();
  result = 1;
done:
  free(words);
  free(files);
  free(tracks);
  return result;
}

// --- opening one ---------------------------------------------------------------------------------------------------

int kit_host_disc(const char *path) {
  kit_host_disc_close();
  int file = open_file(path);
  if (file < 0) return -1;
  static uint8_t head[0x9400];
  size_t there = disc.files[file].size < sizeof head ? (size_t)disc.files[file].size : sizeof head;
  int found = 0;
  if (!read_at(file, 0, head, sizeof head)) found = went_wrong("Can't read the disc", path, errno);
  else if (has(head, there, 0, "MComprHD") || has(head, there, 0, "CISO") || has(head, there, 0, "ZISO")) {
    found = went_wrong("A CHD, a CSO or a ZSO isn't read on a computer yet, where an ISO, or a BIN with its .cue, is", path, 0);
  } else if (looks_like_cue(head, there)) found = cue_disc(path, file);
  else {
    // a BIN: raw sectors, the mode in the first one's header, or where its volume is
    int mode = there >= 16 && memcmp(head, SYNC, 12) == 0 && (head[15] == 1 || head[15] == 2) ? head[15] : has(head, there, 16 * RAW + 25, "CD001") ? 2 : has(head, there, 16 * RAW + 17, "CD001") ? 1 : 0;
    if (mode) {
      uint64_t sectors = disc.files[file].size / RAW;
      int type = mode == 1 ? KIT_TRACK_MODE1 : KIT_TRACK_MODE2;
      add_track(1, type, 0, 0, (uint32_t)sectors);
      add_extent(0, (uint32_t)sectors, RAW, file, 0, 0, type);
      cd_done();
      found = 1;
    } else if (has(head, there, 0x8001, "CD001")) found = sector_disc(file, path);
  }
  if (found != 1) {
    kit_host_disc_close();
    return found;
  }
  disc.open = 1;
  // what the page tells the game of its disc before the game starts (kit/c/game.js)
  dp_disc(disc.kind, disc.sectors, disc.layer_break);
  for (int i = 0; i < disc.track_count; i++) dp_disc_track(disc.tracks[i].number, disc.tracks[i].type, disc.tracks[i].first, disc.tracks[i].pregap, disc.tracks[i].sectors);
  return 1;
}

// --- reading it ----------------------------------------------------------------------------------------------------

// the kind of track sector `lba` is in, its pregap with it
static int type_at(uint32_t lba) {
  int type = disc.tracks[0].type;
  for (int i = 0; i < disc.track_count; i++) if (lba + disc.tracks[i].pregap >= disc.tracks[i].first) type = disc.tracks[i].type;
  return type;
}
static const extent *extent_at(uint32_t lba) {
  for (int i = 0; i < disc.extent_count; i++) if (lba >= disc.extents[i].lba && lba - disc.extents[i].lba < disc.extents[i].count) return &disc.extents[i];
  return NULL;
}

// one CD sector as the drive reads it, 2352 bytes, from what its file keeps of it
static int cd_sector(uint32_t lba, uint8_t *sector) {
  const extent *e = extent_at(lba);
  int type = type_at(lba);
  memset(sector, 0, RAW);
  if (!e) {
    // between what's kept, as a pregap a .cue says is there and isn't in its file: silence, or an empty sector
    if (type != KIT_TRACK_AUDIO) make_sector(sector, lba, type == KIT_TRACK_MODE1 ? 1 : 2, 1);
    return 1;
  }
  uint8_t stored[RAW];
  if (!read_at(e->file, e->at + (uint64_t)(lba - e->lba) * e->size, stored, e->size)) return 0;
  // sound kept with its bytes the other way round
  if (e->swap) {
    for (uint32_t i = 0; i + 1 < e->size; i += 2) {
      uint8_t low = stored[i];
      stored[i] = stored[i + 1];
      stored[i + 1] = low;
    }
  }
  if (e->size == RAW) memcpy(sector, stored, RAW);
  else if (e->size == DATA) {
    memcpy(sector + (type == KIT_TRACK_MODE1 ? 16 : 24), stored, DATA);
    make_sector(sector, lba, type == KIT_TRACK_MODE1 ? 1 : 2, 1);
  } else if (e->size == 2336) {
    // Mode 2 without its sync and header: its subheader, data, EDC and ECC are kept, so only those two are made
    memcpy(sector, SYNC, 12);
    msf(lba, sector + 12);
    sector[15] = 2;
    memcpy(sector + 16, stored, 2336);
  } else if (e->size == 2324) {
    memcpy(sector + 24, stored, 2324);
    make_sector(sector, lba, 2, 2);
  }
  return 1;
}

uint32_t kit_host_disc_read(uint32_t lba, uint32_t count, uint8_t *to) {
  if (!disc.open || lba >= disc.sectors) return 0;
  if (count > disc.sectors - lba) count = disc.sectors - lba;
  if (disc.kind == KIT_DISC_DVD) {
    if (!read_at(disc.extents[0].file, (uint64_t)lba * DATA, to, (size_t)count * DATA)) {
      went_wrong("Can't read the disc's sectors", "", errno);
      return 0;
    }
    return count;
  }
  for (uint32_t i = 0; i < count; i++) {
    if (!cd_sector(lba + i, to + (size_t)i * RAW)) {
      went_wrong("Can't read the disc's sectors", "", errno);
      return i;
    }
  }
  return count;
}

int kit_host_disc_serve(void) {
  if (!disc.open) return 1;
  // every run of sectors the game has asked for, the one it waits for first (disc.c)
  for (uint32_t count; (count = dp_disc_wanted());) {
    uint32_t lba = dp_disc_wanted_lba(), there = lba < disc.sectors ? disc.sectors - lba : 0;
    // where they go is asked only now, as the page asks once it has read them
    uint8_t *to = dp_disc_buffer();
    if (!to || kit_host_disc_read(lba, count, to) != (count < there ? count : there)) return 0;
    dp_disc_have();
  }
  return 1;
}

int kit_host_disc_answer(void *unused) {
  (void)unused;
  return kit_host_disc_serve();
}
