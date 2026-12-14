// The Extras' places inside the game's own functions (extras.c), for what an Extra changes while the player moves,
// as the JavaScript game's player.js has them there. A MATCHING build has none of them, and with an Extra off each
// does nothing, so the game then plays exactly what it did.
#ifndef SONIC_ADVANCE_EXTRA_HOOKS_H
#define SONIC_ADVANCE_EXTRA_HOOKS_H
#ifndef MATCHING

struct StagePlayer;

/** Boost Mode, before the player moves (Task_PlayerMain, after PlayerWaterUpdate): whether it starts or ends, and its
 *  top speed and acceleration in place of the ones just set (player.js boostModeState and topSpeed). */
void sa_boost_state(struct StagePlayer *p);
/** Running at the top speed fills its meter (PlayerMoveLeft and PlayerMoveRight; player.js walk). */
void sa_boost_fill(struct StagePlayer *p, int at_top);
/** In it the ground speed is capped at 15 before the player moves (PlayerGroundAccel; player.js capBoostMode). */
void sa_boost_cap(struct StagePlayer *p);
/** A booster puts Sonic straight into it (booster.c; boosters.js). */
void sa_boost_enter(struct StagePlayer *p);
/** A side spring throwing Sonic faster than 9 from the ground does too (spring.c; springs.js side). */
void sa_boost_spring(struct StagePlayer *p);
/** A hit ends it (Coll_DamagePlayer; player.js hurt). */
void sa_boost_hit(struct StagePlayer *p);
/** The camera's sideways speed limit, lower for a while after it starts (camera.c; camera.js boostSpeedX). */
int sa_boost_camera(int cap);

/** Widescreen: the camera a zone's background scrolls by (UpdateCamera), that of a 240 x 160 screen in the view's
 *  middle, which near an act's edges stops where the view does (renderer.js, the background fixed to the view). */
/** Sonic Advance 2's tricks: moves him in place of his own movement while a trick has him, and says so. */
int sa_trick_step(struct StagePlayer *p);
/** Moves a sprite that belongs to the background to where the wide view has the background. */
void sa_wide_bg_sprite(s16 *x, s16 *y);
void sa_wide_bg_camera(void (*update)(s32, s32), s32 *x, s32 *y);

#endif
#endif
