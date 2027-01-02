/* Game-styled mod menu (port/rvl-extra/gamemenu.cpp, docs/port/MOD_MENU.md).

   The menu is a list of pages; a page is a list of rows that the code owning the settings builds
   fresh every frame (so a row always shows the current value). gamemenu.cpp draws them with the
   game's own window frame, font and pointer, and moves through them with the port's input
   actions (D-pad / left stick / arrow keys, Confirm, Cancel) and the mouse. C++ only. */
#ifndef FE10_GAMEMENU_H
#define FE10_GAMEMENU_H

#ifdef __cplusplus
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct SDL_Surface;
SDL_Surface* fe10_load_png(const char* file);   /* SDL_LoadPNG, safe on the game's thread (pointer.cpp) */

/* one key or button in the hint line at the bottom of the menu (input.cpp fills it, gamemenu.cpp
   draws it), or in a row of the pages with the controls */
struct GKey {
    enum Shape { Cap, Pill, Face, Cross, Circle, Square, Triangle, DpadV, DpadH };
    Shape shape = Cap;   /* Cap: key of the keyboard; Pill: shoulder button, stick ...; Face: round, one letter */
    std::string text;
    int color = 0;       /* Face: 0 white, 1 green, 2 red, 3 blue, 4 yellow */
    std::string picture; /* the button-icons mod's (fe10/keyicons.h), drawn instead when it is there */
    int dir = 0;         /* a d-pad or stick pushed one way: 1 up, 2 down, 3 left, 4 right */
    bool plus = false;   /* held together with the one before */
};
struct GRow {
    enum Kind {
        Section,   /* opens a page (act); names[0], if any, is shown as its value (Action too) */
        Toggle,    /* names = {Off, On}; cur 0/1; set(v) */
        Choice,    /* names[]; cur; set(i); left/right steps, Confirm steps forward */
        Action,    /* act() on Confirm */
        Info,      /* text only, not selectable */
    } kind = Info;
    std::string label;
    std::vector<std::string> names;
    int cur = 0;
    std::function<void(int)> set;
    std::function<void()> act;
    std::string help;        /* shown at the bottom while the row is selected */
    std::string note;        /* a line of its own below the row, highlighted (restart needed) */
    bool enabled = true;
    bool warn = false;       /* Info: highlighted note (restart needed ...) */
    bool wrap = false;       /* Info: wrapped over several lines */
    bool scroll = false;     /* Info: can be selected, so that a long text scrolls */
    bool head = false;       /* Info: the name of a group of rows */
    int indent = 0;          /* steps to the right: the row belongs to the one above */
    bool inputs = false;     /* keys and buttons stand as pictures where the value would be */
    std::vector<GKey> keys, buttons;   /* without inputs: keys stand before the name */
};
using GRows = std::vector<GRow>;

/* row helpers (gamemenu.cpp); the setters save settings.ini and tell the mod layer */
GRow grow_info(const std::string& text, bool warn = false);
GRow grow_toggle(const std::string& label, const char* key, const std::string& help, int def = 0);
GRow grow_choice(const std::string& label, const char* key, std::vector<std::string> vals,
                 std::vector<std::string> names, const std::string& help, const char* def = nullptr);
GRow grow_action(const std::string& label, std::function<void()> act, const std::string& help = {});
GRow grow_section(const std::string& label, const char* page, const std::string& help);   /* opens the page with that title */
GRow grow_head(const std::string& text);
/* a choice that offers only the usual values; `more` are values that still count (Advanced View, older
   versions) and are listed only while one of them is set */
struct GMore { const char *val, *name; };
GRow grow_choice_more(const std::string& label, const char* key, std::vector<std::string> vals, std::vector<std::string> names,
                      const std::string& help, const char* def, const std::vector<GMore>& more);

/* A small game-style list window (rewind steps ...): same frame, font, highlight bar, gauntlet and
   button glyphs as the menu. The caller owns the selection and the input; this only draws it
   (every frame while it is shown, from the game thread inside the ImGui frame) and reports the
   mouse. */
/* what the player presses for action a (and b: a pair of directions), for the device used last:
   keyboard and mouse (also at the start) or the controller. Empty: the touch overlay */
std::vector<GKey> fe10_input_hint(int a, int b = -1);
std::string fe10_input_name(int a);   /* the same as a word: "Space", "Triangle" */

struct GPopupItem {
    std::string label;   /* left, in the menu font */
    std::string tag;     /* right, dimmer (turn number ...) */
    bool dim = false;
    std::string sub;       /* second, smaller line: the list gets higher rows with a picture on the left */
    std::string picture;   /* its key for GPopup::load */
};
struct GPopup {
    std::string title;
    std::vector<GPopupItem> items;
    int sel = 0;
    int rows = 6;                         /* visible rows; more items scroll */
    int width = 300;                      /* game pixels (the full mod menu is 520) */
    std::vector<std::string> notes;       /* lines below the list */
    int warnNote = -1;                    /* note index drawn in the warning colour */
    struct Hint { int glyph; std::string text; };   /* glyph: 0 up/down, 1 left/right, 2 cancel, 3 confirm */
    std::vector<Hint> hints;
    int anim = 0;                         /* frames since opened (fade in) */
    bool fit = false;                     /* wider than width when an entry needs it (up to 600) */
    std::vector<std::string> fitNotes;   /* with fit: every note this window can show, so that its width stays the same */
    std::string help;                     /* wrapped text below the notes, up to three lines */
    std::string big;                      /* key of a larger picture above the list */
    bool (*load)(const std::string& key, std::vector<uint8_t>& png) = nullptr;   /* pictures, kept once loaded */
};
struct GPopupResult {
    int clicked = -1;   /* item under a mouse click, or -1 */
    int wheel = 0;      /* -1 / +1: mouse wheel over the window */
};
GPopupResult fe10_gamemenu_popup(const GPopup& p);
void fe10_gamemenu_picture_changed(const std::string& key);   /* load it again */
/* RGBA to a PNG of at most w x h, every pixel the mean of those it covers (any thread) */
std::vector<uint8_t> fe10_small_png(const uint8_t* rgba, unsigned sw, unsigned sh, unsigned w, unsigned h);
/* the picture of the game without any window, to fn on a thread of its own (gx_aurora.cpp, any thread) */
void fe10_gfx_request_picture(const std::string& key, void (*fn)(const std::string& key, const uint8_t* rgba, unsigned w, unsigned h));
/* one-line message in a small window near the top of the picture; frames = how long it has been shown */
void fe10_gamemenu_message(const std::string& text, int frames, bool warn = false);

/* page builders, each in the file that owns the state */
void fe10_rows_graphics(GRows& r);    /* mods.cpp */
void fe10_rows_textures(GRows& r);
void fe10_rows_customize(GRows& r);
void fe10_rows_units(GRows& r);
void fe10_rows_mods(GRows& r);
bool fe10_textures_outdated(void);    /* the HD pack was made by an older version */
void fe10_rows_tempo(GRows& r);
void fe10_rows_interface(GRows& r);
void fe10_rows_rules(GRows& r);
void fe10_rows_testmap(GRows& r);     /* testmap_ui.cpp: a page of the test map only */
void fe10_rows_testmap_enter(GRows& r);   /* the last row of the page "Game Rules" */
void fe10_rows_turbo(GRows& r);       /* input.cpp */
void fe10_rows_controls(GRows& r);
void fe10_rows_interface_buttons(GRows& r);   /* part of the page "Interface" */
void fe10_rows_bindings(GRows& r);
void fe10_rows_control_edit(GRows& r);   /* the inputs of the control chosen there */
std::string fe10_input_prompt(int action);     /* its key, or its mouse button while the mouse is used; "" without one */
std::vector<std::string> fe10_input_pad_roles(int action, const std::string& usual);   /* its button on the controller (keyicons.cpp) */
const char* fe10_input_pad_style(void);        /* the controller in use: "Xbox", "PlayStation" or "Switch" */
std::string fe10_input_key_name(int action);   /* its first key, "" without one */
std::vector<GKey> fe10_input_pad_keys(int action);   /* its first binding on the controller */
GKey fe10_input_key(int action);               /* the same to draw; no text without one */
void fe10_rows_touch(GRows& r);       /* touch.cpp */
void fe10_rows_rewind(GRows& r);      /* rewind_ui.cpp */
void fe10_rows_checkpoints(GRows& r); /* checkpointmenu.cpp: part of the same page */
std::string fe10_checkpoints_status(bool* warn);   /* its last line */
GRow fe10_input_control_row(int action);   /* a control of the page "Keys and Buttons" (input.cpp) */
void fe10_rows_saves(GRows& r);       /* savetransfer.cpp */
void fe10_rows_export(GRows& r);
void fe10_rows_por(GRows& r);
void fe10_rows_updates(GRows& r);     /* update.cpp */
void fe10_saves_menu(void);           /* savetransfer.cpp: Advanced View section */

/* replacement PNG for a texture key "tex1_..." in the enabled mods (mods.cpp), honouring the
   texture category switches (cat: 2 fonts, 3 other); "" = none */
std::string fe10_mods_find_texture(const std::string& key, int cat);
#endif

#ifdef __cplusplus
extern "C" {
#endif
void fe10_saves_frame(void);            /* game thread, every frame: save export/import jobs (savetransfer.cpp) */
void fe10_gamemenu_frame(int drawUi);   /* game thread, from fe10_mods_frame (input, sounds, draw) */
void fe10_gamemenu_opened(int how);     /* the menu was opened (0 key/pad, 1 game menu entry) */
void fe10_gamemenu_closed(void);
int fe10_gamemenu_classic(void);        /* 1: the classic ImGui window is shown instead */
void fe10_gamemenu_set_classic(int on);
void fe10_gamemenu_go(const char* title);       /* game thread: open the page with that title */
void fe10_gamemenu_select(const char* label);   /* any thread: select the row with that label (a literal) */
void fe10_menu_sound(const char* name); /* game thread: one of the game's SFX_SYS_* sounds */
void fe10_mods_settings_changed(void);  /* re-apply mod/texture switches (mods.cpp) */
int fe10_present_aspect(void);          /* FE10_ASPECT_* the picture is shown with (mods.cpp) */
#ifdef __cplusplus
}
#endif

#endif
