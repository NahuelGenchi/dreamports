# The carousel's tasks and the big bumper's slanted-face check match by bytes only with C shaped for agbcc.

About: 0x08085408; 0x080858B4; 0x0807B13C; Casino Paradise Zone act 1

Proof: #1886; #2434

The riding task at 0x080858B4 matches once its stand-up is a block of its own, `do { } while (0)`: agbcc's CSE stops at a loop's end, so the zero the byte stores worked out inside isn't reused for the speed after it. The idle task at 0x08085408 matches with a few lines that do nothing at run time, under MATCHING alone: they make the compiler work out worldX shifted once before the loop and test i twice before it reads the first character. The bumper check, the run from 0x0807B13C to 0x0807B96C, matches with its multiplayer scan as a do-while left by a goto, and each of its four throws ending with its own sound and result, with no shared tail: the copies the compiler later merges still decide which registers come next. Before these, `twin --memories` over five seeds couldn't prove the carousel's tasks: some of their ways can't happen in the game, a bit tested again at 0x08085A04 and 0x08085A50 after a call that can't write it, and a division at 0x08085716 of a gap held within 8 pixels, and `untouched --decided` can't rule them out yet (#2434).
