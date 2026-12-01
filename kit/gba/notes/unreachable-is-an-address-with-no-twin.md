# A stop that only says "unreachable" is an address kept in memory that has no twin yet.

About: twins; kit_twin; prove; a game made a function at a time; RuntimeError: unreachable

Proof: #1902; sonic-neo-green-hill

A function a twin calls by name and nobody has written stops the game with its name, "The game called …, which has no code in it yet." A function reached through an address kept in memory, as a task's main function, its destructor or an entity's maker in the stage's table is, goes through `kit_twin`, and an address with no twin there ends in a trap, which `prove` shows as `RuntimeError: unreachable` with no name. In Sonic Advance's Neo Green Hill act 1 the stop at frame 2607 was the GamiGami's maker, 0x0806BC80, from the stage's table of entities, and the one at frame 2625 the task at 0x0801FF94. Neither was a function the code before it names. Each was found by giving `kit_twin` a second way to stop, a write out of memory, for half of the part's functions with no twin, and halving again, eight runs of `prove --quick` in all. Addresses compared there with plain `==` built as usual, while a `switch` over them stopped the game at its first frame.
