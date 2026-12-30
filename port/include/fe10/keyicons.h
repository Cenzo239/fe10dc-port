/* fe10/keyicons.h: the game's button prompts as the player's own keys (port/rvl-extra/keyicons.cpp).
   Game thread. C++ */
#ifndef FE10_KEYICONS_H
#define FE10_KEYICONS_H

#include <string>

/* every frame. folder: the button-icons mod's Keyboard kit while the button icons are set to it,
   else "" */
void fe10_keyicons_frame(const std::string& folder);
bool fe10_keyicons_shown(void);

#endif
