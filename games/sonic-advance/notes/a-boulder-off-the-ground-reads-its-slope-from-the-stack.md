# A boulder with no ground under it reads its slope from the stack, so the local has to live on the console's stack.

About: Angel Island Zone act 1; sonic-angel-island

Proof: #1890; sonic-angel-island

`Task_BoulderMain` (0x0808FD30) asks `EntitySensorCast` (0x08040164) for the ground under a rolling boulder and adds the cosine of the slope it gives to the boulder's speed across. Where the tile holds no ground, `EntitySensorCast` gives a distance and writes no slope, so the boulder reads what its own four bytes of stack held, left there by earlier calls. In `sonic-angel-island`, with the function proven by the same bytes, the work memory first differed after frame 4832 by three bytes of the boulder's task, at 0x030028C4 and 0x030028CC to 0x030028CD: its speed across was 0x2A9 in the original and 0x29D in the Dreamport, and its place across followed.

The C read the slope inside the `COS` macro, and `.dreamports/c/stack/sonic-advance/c/gaps.txt` said `Task_BoulderMain: its local rotation is used in a macro, so it stays off the console's stack`. With the sine table read by its own name on that line, the local is on the console's stack, the function is still the same bytes, and the recording matches past that frame.
