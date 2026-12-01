# The solid object's side push, 0x0800CBBC, differs in the function check when called alone, and not through its caller.

About: sub_800CBBC; sub_800C934; sub_80096B0; Neo Green Hill Zone act 1

Proof: #1902; #2151; sonic-neo-green-hill; time-attack-death

`twin` calls `sub_800CBBC` from the memory of time-attack-death at frame 3,448, with its answer kept at 0x03007E60, 24 bytes over where the call's stack starts, 0x03007E48. The player there walks right into the object's left side on the ground, so the original's instructions write the pushed and left-side flags to the answer, and the check says the original left it 0 while the twin left the flags. With each part of the twin's push taken out in turn, the check said the original zeroed both speeds, as the push does, and wrote nothing at all to the answer. Called through `sub_80096B0`, which keeps the answer in its own frame and gives it back, the same twins leave the same memory and give back the same over 2,000 calls, and in play the recording matches from frame 2,625, where the spikes first ask, to 2,637. The cause was the check: the floor probe divides through the BIOS, and while a `swi` ran the check took the game's stack over the call as the BIOS's own and put it back, the answer with it. Since #2151 it counts only what the BIOS uses in its own mode, and `sub_800CBBC` is proven by the same memory, every path taken.
