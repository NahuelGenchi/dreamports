# The solid object's side push, 0x0800CBBC, differs in the function check when called alone, and not through its caller.

About: sub_800CBBC; sub_800C934; sub_80096B0; twin; spikes; Neo Green Hill Zone act 1

Proof: #1902; sonic-neo-green-hill; time-attack-death

`twin` calls `sub_800CBBC` from the memory of time-attack-death at frame 3,448, with its answer kept at 0x03007E60, 24 bytes over where the call's stack starts, 0x03007E48. The player there walks right into the object's left side on the ground, so the original's instructions write the pushed and left-side flags to the answer, and the check says the original left it 0 while the twin left the flags. With each part of the twin's push taken out in turn, the check said the original zeroed both speeds, as the push does, and wrote nothing at all to the answer. Called through `sub_80096B0`, which keeps the answer in its own frame and gives it back, the same twins leave the same memory and give back the same over 2,000 calls, and in play the recording matches from frame 2,625, where the spikes first ask, to 2,637. Why the check reads the answer as untouched in the call alone wasn't found.
