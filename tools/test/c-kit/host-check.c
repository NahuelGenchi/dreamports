// A second program on the kit's host (kit/c/host.h), for the kit's test (both-ways.mjs), beside the one that plays a
// list of buttons (kit/c/native.c): it runs the game that waits (waits.c) with A held, so the game pauses twice in a
// frame, and answers the pauses itself, as a program that reads a disc's sectors will. It says no to one of them, and
// then goes on with the same frame. Each line it prints is a thing the test reads.
//
//   host-check <copy> <a file that isn't there>
#include <stdio.h>
#include "console.h"
#include "host.h"

void dp_start(void);
uint32_t *dp_draw(void);

typedef struct {
  int asked, refuse_at;
} answers;

// what a pause is answered with: here nothing is fetched, the asking is counted, and one asking is refused
static int answer(void *with) {
  answers *a = with;
  a->asked++;
  return a->asked != a->refuse_at;
}

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  // a copy that isn't there is said, and the game is given nothing
  printf("missing copy read: %d\n", kit_host_copy(argv[2]));
  printf("missing copy said: %s\n", kit_host_problem() ? "yes" : "no");
  kit_host_forget();
  int read = kit_host_copy(argv[1]);
  printf("copy read: %d, %u bytes, problem after: %s\n", read, (unsigned)kit_copy_size, kit_host_problem() ? "yes" : "no");
  kit_host_start_point("");
  dp_start();

  answers a = { 0, 3 };
  int frame = 0, went = 0, refused = -1, paused_after = -1, went_on = -1;
  for (; frame < 200 && refused < 0; frame++) {
    int again = kit_host_frame(BUTTON_A, answer, &a);
    if (again >= 0) went += again;
    else {
      refused = frame;
      paused_after = kit_frame_paused();
      // the same frame, from where it paused: the answer says yes from here on
      went_on = kit_host_frame(BUTTON_A, answer, &a);
    }
  }
  printf("frames that went on before the refusal: %d\n", went);
  printf("refused: %s, still paused after: %d\n", refused >= 0 ? "yes" : "no", paused_after);
  printf("the same frame went on after: %d, paused after: %d\n", went_on, kit_frame_paused());
  printf("asked: %d\n", a.asked);
  // with no answer at all, a paused frame is just called again
  int plain = 0;
  for (int i = 0; i < 200; i++) plain += kit_host_frame(BUTTON_A, NULL, NULL);
  printf("with no answer, frames went on: %s\n", plain > 0 && plain % 2 == 0 ? "yes" : "no");
  printf("picture: %s\n", dp_draw() ? "yes" : "no");
  return 0;
}
