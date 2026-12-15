# The colours under water can be the next frame's, once the Egg Spider is beaten.

About: sonic-ice-mountain-act-2

Proof: #741; sonic-ice-mountain-act-2

After the boss of `sonic-ice-mountain-act-2` is beaten the game has little left to do each frame, and on stage clock values 13048, 13114 to 13126 and 13189 to 13201 the original's lines under the water show colours that the next frame's palette animations made. The water's interrupt copies the colours under water when its line comes, so on those frames the next frame's tasks must already have run by then, which depends on the console's timing and is not counted here. The C before #1790 kept those values in a list, measured from the original, and took the colours under water from the next frame's palette on them. The C since then has no such list, so these frames differ there until the act's work keeps the console's time (the-water-line-can-come-before-the-frames-work-is-over.md).
