#ifndef RN_UNLOCK_H
#define RN_UNLOCK_H
/* The mod menu's "Unlock extras" (extras.unlock, port/rvl-extra/gameplay.cpp): the Sound Room and the
   replay rooms show everything. Asked where these screens read the save, not in fn_802454C8 /
   fn_80245368: the game marks a track as heard only when fn_802454C8 says it is not yet. */
#if TARGET_PC
#ifdef __cplusplus
extern "C"
#else
extern
#endif
int fe10_extras_unlocked(void);
#define SEEN(c) ((c) || fe10_extras_unlocked())
#else
#define SEEN(c) (c)
#endif
#endif
