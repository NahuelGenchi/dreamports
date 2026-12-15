# The water line's interrupt can come before the frame's work is over, and gFlagsPreVBlank shows which came first.

About: Ice Mountain Zone act 1; sonic-ice-mountain; sonic-ice-mountain-act-2; the water; gFlagsPreVBlank

Proof: #1888; sonic-ice-mountain

`WaterVCountIntr` (0x0804C9A0) sets bits 0 and 1 of `gFlags`, which ask for the palettes to be loaded again, when the display reaches the water's line. The main loop copies `gFlags` to `gFlagsPreVBlank` (0x03002030) when the frame's tasks are over, before it waits for the V-blank. So the copy has the two bits when the line came first, and not when the work was over first.

In the original's `sonic-ice-mountain` the water's line (the byte at 0x03006081) is 80 at frame 4870, and the copy holds 0x50. At frame 4871 the line is 77 and the copy holds 0x53. At 4872 and 4875 it holds 0x53 too, at 4873 and 4874 it holds 0x52 and 0x50, with the line at 72 and 70, and at 4893 and 4894 it holds 0x53, with the line at 44 and 41. So around lines 70 to 77 it goes by how long that frame's work took.

The C keeps the console's time up to the first wait for a V-blank and on the screens its runs are timed on, not during an act: it does a frame's work first and draws the lines after, so the copy never has the bits there. That's the first difference in the work memory, at 0x03002030 after frame 4871. The waves that start a line late, from frame 4850, come from the same interrupt and the same missing time (the-waves-can-start-a-line-late.md). Both need the act's work timed as the screens' is (`c/src/time.h`).
