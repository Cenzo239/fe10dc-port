/* fe10/keyicons.h: the game's button prompts as the player's own keys (port/rvl-extra/keyicons.cpp).
   Game thread. C++ */
#ifndef FE10_KEYICONS_H
#define FE10_KEYICONS_H

#include <string>

/* every frame. folder: the button-icons mod's Keyboard kit while the button icons are set to it,
   or to a controller, else "". style: that controller's variant, "" for the keyboard; its sheets are changed
   only where the player has bound other buttons */
void fe10_keyicons_frame(const std::string& folder, const std::string& style);
bool fe10_keyicons_shown(void);
std::string fe10_keyicons_code(int action, const std::string& picture);   /* for the game's help texts */
void fe10_keyicons_short(std::string& text);   /* a help bar's line with one cell per button */

/* the same pictures for the port's own menus and hints. mod: the button-icons mod's folder ("" = none or
   switched off), style: the controller's variant. name: "pad/<role>" (styles.tsv) or an input ("Space").
   false: there is none. id for ImGui (ImTextureID), aspect = width / height; h: the height it is drawn at */
void fe10_keyicons_source(const std::string& mod, const std::string& style, bool sheets);   /* sheets: the game shows them too */
bool fe10_keyicons_picture(const std::string& name, float h, unsigned long long* id, float* aspect);

#endif
