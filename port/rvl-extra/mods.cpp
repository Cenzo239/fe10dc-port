/* Mod layer: mod folder, texture replacement switches and the overlay menu. docs/port/MODS.md.

   Textures are replaced by Aurora (aurora::texture, lib/gfx/texture_replacement.cpp): when the
   game binds a GX texture, Aurora hashes its bytes and looks for a registered file named
   tex1_{w}x{h}_{texhash}[_{tluthash}]_{fmt}.png|.dds (the Dolphin texture pack scheme). This
   file only decides WHICH folders are registered:

     <user dir>/mods/<mod>/mod.ini              optional: [mod] name, description, priority,
                                                 default = on|off, variants = a,b (then all
                                                 folders below live in <mod>/<variant>/),
                                                 labels = A,B (menu names of the variants)
     <user dir>/mods/<mod>/files/...            disc file overlay (dvd_rvl.cpp, at start)
     <user dir>/mods/<mod>/videos/<name>.webm   replacement movies (hdmovie.cpp, HD_MOVIES.md)
     <user dir>/mods/<mod>/textures/portraits/   Face/ portraits and their parts
     <user dir>/mods/<mod>/textures/illustrations/  illust/ support/ending art
     <user dir>/mods/<mod>/textures/fonts/       Fonts/*.cms glyph sheets (sharp text)
     <user dir>/mods/<mod>/textures/other/       everything else (also files directly in textures/
                                                 and any unknown subfolder)
     <user dir>/mods/<mod>/textures/icons/       window/icon*.cms sheets: item, weapon, skill and
                                                 affinity icons (+ their flash palettes)
     <user dir>/mods/<mod>/textures/<cat>-original/  only for "categories = ignore" mods: what the
                                                 mod shows while category <cat> is set to original
                                                 (button-icons: its glyphs on the original icons)

   Switches (settings.ini, see settings.cpp):
     [textures] portraits / illustrations / fonts / other / icons = hd | original   (default hd)
     [textures] maps / arenas / menus / pointer / cursor / characters = hd | original: the parts of
                                       "other" (texture_areas.inc knows them by the texture's
                                       hash); without a value of their own they follow "other"
     [textures] hd_folder = <folder>   "Mod folder" (Textures page): a texture pack used where
                                       it is (Dolphin layout, any subfolders, or a mod-style
                                       textures/ folder), as mod "hd-folder"; nothing is copied
     [mods] <mod folder name> = on | off                             (default on)

   Every (mod, category) pair is one Aurora ReplacementGroup, registered or unregistered when a
   switch changes. Aurora drops its converted-texture caches on (un)registration, so a switch
   takes effect on the next bind, without reloading game files.

   Hotkeys (main thread, SDL): F1 opens/closes the menu, F2 flips all texture categories between
   hd and original (A/B comparison). */
#include "fe10/testmap.h"
#include "fe10/hdmovie.h"
#include "fe10/mods.h"
#include "fe10/stathelp.h"
#include "fe10/setup.h"
#include "fe10/update.h"
#include "fe10/input.h"
#include "fe10/keyicons.h"
#include "fe10/rewind.h"
#include "fe10/checkpoints.h"
#include "fe10/gamemenu.h"
#include "fe10/ui.h"

#include <dolphin/gx.h>
#include <dolphin/vi.h>
#include <dolphin/gx/GXAurora.h>
#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <aurora/texture.hpp>
#include <imgui.h>
#include <imgui_internal.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>
#ifndef _WIN32
#include <dlfcn.h>
#endif

#include "texture_areas.inc"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <map>
#include <set>
#include <string>
#include <sys/stat.h>
#include <variant>
#include <vector>

extern "C" {   /* texpack.cpp */
void fe10_texpack_open_mods_dir(void);
}
extern "C" {   /* modtools.cpp */
void fe10_pick_folder_async(const char* prompt);
int fe10_pick_folder_poll(char* buf, size_t n);
int fe10_pick_folder_busy(void);
int fe10_bmgen_available(char* why, size_t n);
int fe10_bmgen_start(void);
int fe10_bmgen_running(void);
int fe10_bmgen_poll(char* text, size_t n);
}
std::string fe10_input_bind_text(int action, int col);   /* input.cpp */

namespace {
constexpr const char* kCats[] = {"portraits", "illustrations", "fonts", "other", "icons", "labels"};
constexpr const char* kCatNames[] = {"Portraits", "Illustrations", "Fonts", "Maps, menus, 3D",
                                     "Item and skill icons", "Text labels"};
constexpr int kNumCats = 6;
constexpr int kFonts = 2, kOther = 3;
constexpr int kLabels = 5;
/* the parts of a texture pack (page "Customize Textures"). A pack may keep them all in "other", so the files
   of that category are sorted by their hash; the first six are its parts, the others categories too */
struct Area { const char* name; const uint32_t* hash; size_t n; };
#define AREA(x) {#x, kArea_##x, sizeof kArea_##x / sizeof kArea_##x[0]}
constexpr Area kAreas[] = {AREA(maps), AREA(arenas), AREA(menus), AREA(pointer), AREA(cursor), AREA(characters),
                           AREA(portraits), AREA(illustrations), AREA(icons), AREA(labels)};
#undef AREA
constexpr int kNumAreas = sizeof kAreas / sizeof kAreas[0], kNumParts = 6, kCharacters = 5;
constexpr const char* kButtonIcons = "button-icons"; /* tools/mods/button_icons */
constexpr const char* kSharpFont = "sharp-font";     /* tools/mods/font_build.py */
constexpr const char* kBattleModels = "battle-models"; /* tools/mods/build_battle_models.py */
constexpr const char* kProps = "refined-props";      /* tools/mods/refined_props.py: goes with the battle models */
constexpr const char* kHdFolder = "hd-folder";       /* [textures] hd_folder */

struct Mod {
    std::string id;   /* folder name */
    std::string root; /* folder outside the mods folder ("Set Mod Folder"); "" = <mods>/<id> */
    std::string name, description;
    int priority = 0;
    bool ignoreCats = false; /* mod.ini "categories = ignore": own switch only (xbox-buttons) */
    std::string catDir[kNumCats]; /* empty = no textures in this category */
    std::string origDir[kNumCats]; /* textures/<cat>-original: ignoreCats mods, category set to original */
    std::string loadedDir[kNumCats]; /* the folder the group was loaded from ("" = none) */
    std::vector<std::string> extraDirs; /* unknown subfolders of textures/: counted as "other" */
    bool loaded[kNumCats] = {};
    aurora::texture::ReplacementGroup group[kNumCats];
    size_t files[kNumCats] = {};
    std::vector<std::string> variants; /* mod.ini "variants": subfolders <mod>/<variant>/ */
    std::vector<std::string> labels;   /* mod.ini "labels": menu names of the variants (same order;
                                          folder names stay stable so settings.ini keeps working) */
    std::string variant;               /* the one the texture groups were scanned from */
    bool hasVideos = false;            /* <mod>[/<variant>]/videos: replacement movies */
    bool hasFiles = false;             /* <mod>[/<variant>]/files: game file overlay (restart) */
};

std::vector<Mod> gMods;
std::string gModsDir;
std::string gPackStatus;   /* why the chosen texture folder is not used */
std::string gGenStatus;    /* battle model generator (modtools.cpp) */
int gGenState;             /* 0 idle, 1 running */
std::atomic<bool> gDirty{true}, gMenu{false}, gFlip{false};
bool gInit;
std::set<uint64_t> gButtonHashes;   /* the sheets with the button pictures (what the button-icons mod replaces) */
bool gPackButtons;                  /* a pack's own are shown */

bool isFile(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
bool isDir(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
std::vector<std::string> listDir(const std::string& p, bool dirs) {
    std::vector<std::string> out;
    if (DIR* d = opendir(p.c_str())) {
        while (dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            if (isDir(p + "/" + e->d_name) == dirs) out.push_back(e->d_name);
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}
void readModIni(Mod& m, const std::string& path) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return;
    char buf[512];
    while (fgets(buf, sizeof buf, f)) {
        std::string l(buf);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        size_t eq = l.find('=');
        if (eq == std::string::npos || l[0] == ';' || l[0] == '#' || l[0] == '[') continue;
        auto t = [](std::string s) {
            size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        std::string k = t(l.substr(0, eq)), v = t(l.substr(eq + 1));
        if (k == "name") m.name = v;
        else if (k == "description") m.description = v;
        else if (k == "priority") m.priority = atoi(v.c_str());
        else if (k == "categories") m.ignoreCats = v == "ignore";
        else if (k == "labels")
            for (size_t a = 0; a <= v.size();) {
                size_t b = v.find(',', a);
                if (b == std::string::npos) b = v.size();
                m.labels.push_back(t(v.substr(a, b - a)));
                for (const char* w : {"TeX Gyre ", " Linotype"})   /* names of our sharp fonts: too long for the menu */
                    if (size_t i = m.labels.back().find(w); i != std::string::npos) m.labels.back().erase(i, strlen(w));
                a = b + 1;
            }
    }
    fclose(f);
}

void scan();
void rescanMods() {
    for (Mod& m : gMods)
        for (int c = 0; c < kNumCats; c++) aurora::texture::unregister_replacements(m.group[c]);
    scan();
    gDirty = true;
}

/* "Automatic", the default of the button icons: the controller in use, or the keys (keyicons.cpp) */
bool autoIcons(const Mod& m) {
    return m.id == kButtonIcons && !strcmp(fe10_setting("mods.button-icons.variant", "auto"), "auto");
}
std::string wantVariant(const Mod& m) {
    if (autoIcons(m)) {
        const std::string v = fe10_input_by_key() ? "Keyboard" : fe10_input_pad_style();
        for (const std::string& x : m.variants)
            if (x == v) return v;
    }
    return fe10_mod_variant(gModsDir.c_str(), m.id.c_str());
}

void fill(Mod& m) {
    for (int c = 0; c < kNumCats; c++) m.catDir[c].clear(), m.origDir[c].clear();
    m.extraDirs.clear();
    m.variant = wantVariant(m);
    std::string root = (m.root.empty() ? gModsDir + "/" + m.id : m.root) + (m.variant.empty() ? "" : "/" + m.variant);
    std::string tex = root + "/textures";
    m.hasFiles = isDir(root + "/files");
    m.hasVideos = isDir(root + "/videos");   /* played by hdmovie.cpp */
    if (!m.root.empty() && !isDir(tex)) {
        /* a pack folder from "Set Mod Folder": the chosen folder itself; the category folders
           when it has them (it is a mod's textures/), else everything in it (Aurora loads any
           subfolders) counts as "other" */
        tex = root;
        bool cats = false;
        for (const std::string& sub : listDir(tex, true))
            for (int i = 0; i < kNumCats; i++) cats |= sub == kCats[i];
        if (!cats) {
            m.catDir[kOther] = tex;
            return;
        }
    }
    if (isDir(tex)) {
        for (const std::string& sub : listDir(tex, true)) {
            int c = -1;
            int o = -1;
            for (int i = 0; i < kNumCats; i++) {
                if (sub == kCats[i]) c = i;
                if (sub == std::string(kCats[i]) + "-original") o = i;
            }
            if (c >= 0) m.catDir[c] = tex + "/" + sub;
            else if (o >= 0) m.origDir[o] = tex + "/" + sub;
            else m.extraDirs.push_back(tex + "/" + sub);
        }
        /* loose files in textures/ belong to "other" (only when there is no category folder) */
        bool any = !m.extraDirs.empty();
        for (int c = 0; c < kNumCats; c++) any |= !m.catDir[c].empty() || !m.origDir[c].empty();
        if (!any) m.catDir[kOther] = tex;
    } else if (!m.hasFiles && !m.hasVideos && !isFile(gModsDir + "/" + m.id + "/mod.ini") && m.variant.empty()) {
        /* a texture pack dropped in as it is (e.g. a Dolphin pack folder): the whole folder,
           searched recursively for tex1_*.png/.dds, counts as "other" */
        m.catDir[kOther] = root;
    }
}

void scan() {
    gMods.clear();
    gButtonHashes.clear();
    gModsDir = fe10_mods_dir();
    for (const std::string& id : listDir(gModsDir, true)) {
        Mod m;
        m.id = id;
        m.name = id;
        readModIni(m, gModsDir + "/" + id + "/mod.ini");
        std::string vl = fe10_mod_variants(gModsDir.c_str(), id.c_str());
        for (size_t a = 0; a < vl.size();) {
            size_t b = vl.find(',', a);
            if (b == std::string::npos) b = vl.size();
            std::string v = vl.substr(a, b - a);
            v.erase(0, v.find_first_not_of(' '));
            v.erase(v.find_last_not_of(' ') + 1);
            if (!v.empty()) m.variants.push_back(v);
            a = b + 1;
        }
        fill(m);
        if (id == kButtonIcons)
            for (const std::string& v : m.variants)
                for (const std::string& f : listDir(gModsDir + "/" + id + "/" + v + "/textures/other", false))
                    if (auto k = aurora::texture::parse_replacement_filename(f)) gButtonHashes.insert(k->textureHash);
        fprintf(stderr, "fe10: mod '%s' (%s)%s%s%s%s%s%s%s%s\n", id.c_str(), m.name.c_str(),
                m.variant.empty() ? "" : " variant ", m.variant.c_str(), m.catDir[0].empty() ? "" : " portraits",
                m.catDir[1].empty() ? "" : " illustrations", m.catDir[2].empty() ? "" : " fonts",
                m.catDir[kOther].empty() && m.extraDirs.empty() ? "" : " other",
                m.catDir[4].empty() && m.origDir[4].empty() ? "" : " icons", m.catDir[5].empty() ? "" : " labels");
        gMods.push_back(std::move(m));
    }
    std::string ext = fe10_setting("textures.hd_folder", "");
    while (ext.size() > 1 && (ext.back() == '/' || ext.back() == '\\')) ext.pop_back();
    if (!ext.empty() && isDir(ext)) {
        bool dup = false;   /* the folder of an installed mod: that mod already loads it */
        for (const Mod& o : gMods) dup |= ext == gModsDir + "/" + o.id || ext == gModsDir + "/" + o.id + "/textures";
        if (!dup) {
            Mod m;
            m.id = kHdFolder;
            m.root = ext;
            size_t sl = ext.find_last_of("/\\");
            m.name = "HD textures (" + (sl == std::string::npos ? ext : ext.substr(sl + 1)) + ")";
            m.priority = 5;   /* above the packs in the mods folder, below the button icons */
            fill(m);
            fprintf(stderr, "fe10: HD texture folder %s\n", ext.c_str());
            gMods.push_back(std::move(m));
        }
    }
}
/* made by this port from the player's disc; everything else in the mods folder is the player's own */
bool ownMod(const Mod& m) { return m.id == kButtonIcons || m.id == kSharpFont || m.id == kBattleModels || m.id == kProps; }
/* a mod that only brings textures (an HD pack) */
bool isTexPack(const Mod& m) {
    if (m.hasFiles || m.ignoreCats || m.id == kButtonIcons || m.id == kSharpFont || m.id == kBattleModels) return false;
    bool any = !m.extraDirs.empty();
    for (int c = 0; c < kNumCats; c++) any |= !m.catDir[c].empty();
    return any;
}
const Mod* findMod(const char* id) {
    for (const Mod& m : gMods)
        if (m.id == id) return &m;
    return nullptr;
}
std::string modLabel(const Mod& m) {
    if (m.id == "hd-textures") return "HD Textures (Upscale)";   /* the pack's mod.ini name is German */
    if (m.id == kHdFolder) return "HD Textures (mod folder)";     /* any folder name: the path is in the help */
    return m.name;
}
/* any tex1_*.png / .dds within a few folder levels (a check before a folder is used as a pack) */
bool hasTextures(const std::string& dir, int depth = 4) {
    int dirs = 0;
    std::vector<std::string> todo{dir};
    for (size_t i = 0; i < todo.size() && dirs < 400; i++, dirs++) {
        DIR* d = opendir(todo[i].c_str());
        if (!d) continue;
        while (dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            std::string n = e->d_name, p = todo[i] + "/" + n;
            if (isDir(p)) {
                if (std::count(p.begin() + dir.size(), p.end(), '/') <= depth) todo.push_back(p);
                continue;
            }
            if (n.compare(0, 5, "tex1_") == 0 && n.size() > 4) {
                std::string ext = n.substr(n.size() - 4);
                for (char& c : ext) c = (char)tolower((unsigned char)c);
                if (ext == ".png" || ext == ".dds") {
                    closedir(d);
                    return true;
                }
            }
        }
        closedir(d);
    }
    return false;
}
/* the in-game button of the danger zone (Wii B tapped alone on the free map cursor, input.cpp) */
std::string dangerButton() {
    std::string pad = fe10_input_bind_text(FE10_ACT_WII_B, 1), key = fe10_input_bind_text(FE10_ACT_WII_B, 0);
    std::string t = pad != "-" ? pad + " (controller)" : "";
    if (key != "-") t += (t.empty() ? "" : " or ") + key + " (keyboard)";
    return t.empty() ? "Wii B" : t;
}
void loadHdFolder(const std::string& path) {
    if (path.empty()) return;   /* cancelled */
    if (!hasTextures(path)) {
        gPackStatus = "No HD textures found in the mod folder.";
        return;
    }
    fe10_setting_set("textures.hd_folder", path.c_str());
    fe10_setting_set((std::string("mods.") + kHdFolder).c_str(), "on");
    fe10_settings_save();
    rescanMods();
    gPackStatus.clear();
    fprintf(stderr, "fe10: HD textures loaded from %s\n", path.c_str());
}

bool catOn(int c) { return strcmp(fe10_setting((std::string("textures.") + kCats[c]).c_str(), "hd"), "original") != 0; }
bool areaOn(int a) {
    return strcmp(fe10_setting((std::string("textures.") + kAreas[a].name).c_str(),
                               a < kNumParts ? fe10_setting("textures.other", "hd") : "hd"), "original") != 0;
}
bool modOn(const Mod& m);
/* Fonts, Text graphics and Button icons are there three times: made from the disc ("Remastered"), in the
   player's own mods, and the game's.
     [textures] fonts, labels = hd | mods | original     hd = Remastered (the name is older)
     [textures] buttons = mods, else [mods] button-icons = on | off
     [textures] font_files = made | game                 the font files, read at the start (dvd_rvl.cpp)
   Remastered leaves the pictures of the packs out; Mods takes them, and Remastered for what they lack. Where
   nothing of ours is there or switched on, the packs count as before. */
enum { SRC_MADE, SRC_MODS, SRC_ORIGINAL };
int srcOf(const char* key, bool made) {
    const char* v = fe10_setting(key, "hd");
    return !strcmp(v, "original") ? SRC_ORIGINAL : !strcmp(v, "mods") || !made ? SRC_MODS : SRC_MADE;
}
bool madeFonts() {
    const Mod* m = findMod(kSharpFont);
    return m && modOn(*m) && strcmp(fe10_setting("textures.font_files", "made"), "game");
}
bool madeLabels() {
    const Mod* m = findMod(kSharpFont);
    return m && modOn(*m) && !m->catDir[kLabels].empty();
}
int fontSrc() { return srcOf("textures.fonts", madeFonts()); }
int labelSrc() { return srcOf("textures.labels", madeLabels()); }
int buttonSrc() {
    const Mod* m = findMod(kButtonIcons);
    return !m ? SRC_MODS : !modOn(*m) ? SRC_ORIGINAL : !strcmp(fe10_setting("textures.buttons", ""), "mods") ? SRC_MODS : SRC_MADE;
}
unsigned areaMask() {
    unsigned v = 0;
    for (int a = 0; a < kNumAreas; a++) v |= (unsigned)areaOn(a) << a;
    return v;
}
constexpr int kLabelArea = 9;
static_assert(kNumAreas == kLabelArea + 1);
unsigned packMask() { return labelSrc() == SRC_MADE ? areaMask() & ~(1u << kLabelArea) : areaMask(); }
/* a picture of a pack that is not shown because of its button pictures */
bool dropsButtons(const Mod& m) { return !ownMod(m) && buttonSrc() != SRC_MODS && !gButtonHashes.empty(); }
int priority(const Mod& m, int c) {
    /* ours fill in where no pack has lettering (buttons) of its own: under "Remastered" the packs' are not loaded */
    if (m.id == kSharpFont && c == kLabels) return m.priority - 1;
    if (m.id == kButtonIcons && buttonSrc() == SRC_MODS) return -1;
    return m.priority;
}
int areaOf(uint64_t hash) {
    const uint32_t h = (uint32_t)hash;
    for (int a = 0; a < kNumAreas; a++)
        if (std::binary_search(kAreas[a].hash, kAreas[a].hash + kAreas[a].n, h)) return a;
    return kCharacters;   /* not a texture of the disc files as they are: made by the game or by a mod */
}
/* "other" of a texture pack follows the areas; a mod that also brings models belongs together */
bool byArea(const Mod& m, int c) { return c == kOther && !m.ignoreCats && !m.hasFiles; }
void setOther(bool hd) {
    fe10_setting_set("textures.other", hd ? "hd" : "original");
    for (int a = 0; a < kNumParts; a++) fe10_setting_set((std::string("textures.") + kAreas[a].name).c_str(), hd ? "hd" : "original");
}
bool modOn(const Mod& m) { return fe10_mod_enabled(gModsDir.c_str(), m.id.c_str()); }
/* the folder (mod, category) is loaded from now: "" = nothing. A "categories = ignore" mod keeps
   its textures when the category is set to original, from <cat>-original/ when it has one. */
std::string wantDir(const Mod& m, int c) {
    if (!modOn(m)) return "";
    if (!ownMod(m) && ((c == kFonts && fontSrc() == SRC_MADE) || (c == kLabels && labelSrc() == SRC_MADE))) return "";
    const std::string end = std::string(dropsButtons(m) ? "|no buttons" : "") + "|" + std::to_string(priority(m, c)) + "|hd";
    if (byArea(m, c)) {
        const unsigned on = packMask();
        return !on || (m.catDir[c].empty() && m.extraDirs.empty()) ? "" : m.catDir[c] + "|" + std::to_string(on) + end;
    }
    if (catOn(c)) return m.catDir[c].empty() && (c != kOther || m.extraDirs.empty()) ? "" : m.catDir[c] + end;
    if (!m.ignoreCats) return "";
    if (!m.origDir[c].empty()) return m.origDir[c];
    return m.catDir[c].empty() && (c != kOther || m.extraDirs.empty()) ? "" : m.catDir[c] + end;
}

void apply() {
    for (Mod& m : gMods) {
        if (!m.variants.empty() && m.variant != wantVariant(m)) {
            for (int c = 0; c < kNumCats; c++) {
                aurora::texture::unregister_replacements(m.group[c]);
                m.group[c] = {};
                m.loaded[c] = false;
                m.loadedDir[c].clear();
            }
            fill(m);
        }
        for (int c = 0; c < kNumCats; c++) {
            std::string dir = wantDir(m, c);
            if (dir == m.loadedDir[c]) continue;
            if (m.loaded[c]) {
                aurora::texture::unregister_replacements(m.group[c]);
                m.group[c] = {};
            }
            bool want = !dir.empty();
            bool hd = want && dir.size() > 3 && dir.compare(dir.size() - 3, 3, "|hd") == 0;
            if (want) {
                aurora::texture::ReplacementOptions opt{.priority = priority(m, c)};
                m.group[c] = {};
                std::string d0 = hd ? m.catDir[c] : dir;
                if (!d0.empty()) m.group[c] = aurora::texture::load_replacement_directory(d0, opt);
                if (c == kOther && hd)
                    for (auto& d : m.extraDirs) {
                        auto g = aurora::texture::load_replacement_directory(d, opt);
                        m.group[c].registrations.insert(m.group[c].registrations.end(), g.registrations.begin(),
                                                        g.registrations.end());
                    }
                const unsigned on = packMask();
                const bool split = byArea(m, c) && on != (1u << kNumAreas) - 1, noButtons = dropsButtons(m);
                if (split || noButtons) {
                    std::vector<aurora::texture::ReplacementRegistration> keep, drop;
                    for (const auto& g : m.group[c].registrations) {
                        const auto* k = std::get_if<aurora::texture::TextureSourceKey>(&g.key);
                        const bool out = k && ((split && !(on >> areaOf(k->textureHash) & 1)) ||
                                               (noButtons && gButtonHashes.count(k->textureHash)));
                        (out ? drop : keep).push_back(g);
                    }
                    aurora::texture::unregister_replacements(drop);
                    m.group[c].registrations = std::move(keep);
                }
                m.files[c] = m.group[c].registrations.size();
            } else {
                aurora::texture::unregister_replacements(m.group[c]);
                m.group[c] = {};
            }
            m.loaded[c] = want;
            m.loadedDir[c] = dir;
        }
    }
    gPackButtons = false;
    if (buttonSrc() == SRC_MODS)
        for (const Mod& m : gMods)
            for (int c = 0; c < kNumCats && !ownMod(m); c++)
                for (const auto& g : m.group[c].registrations)
                    if (const auto* k = std::get_if<aurora::texture::TextureSourceKey>(&g.key)) gPackButtons |= gButtonHashes.count(k->textureHash) != 0;
}

/* everything at once. MADE_MODS: ours, the packs for the rest (the default); MODS_MADE: the packs first */
bool havePack();
bool haveUnits() { return findMod(kBattleModels) || findMod(kProps); }
/* "Units on the map": the battle models and the rounder map objects */
bool unitsOn() {
    const Mod* p = findMod(kProps);
    return findMod(kBattleModels) ? fe10_setting_bool("map.battle_models_on_map", 1) != 0 : p && modOn(*p);
}
void setUnits(bool on) {
    if (on && findMod(kBattleModels)) fe10_setting_set((std::string("mods.") + kBattleModels).c_str(), "on");
    if (findMod(kProps)) fe10_setting_set((std::string("mods.") + kProps).c_str(), on ? "on" : "off");
    fe10_setting_set("map.battle_models_on_map", on ? "on" : "off");
}
enum { STYLE_MADE, STYLE_MADE_MODS, STYLE_MODS_MADE, STYLE_ORIGINAL, STYLE_CUSTOM };
void setStyle(int s) {
    const char *packs = s == STYLE_MADE_MODS || s == STYLE_MODS_MADE ? "hd" : "original",
               *both = s == STYLE_ORIGINAL ? "original" : s == STYLE_MODS_MADE ? "mods" : "hd";
    for (int c = 0; c < kNumCats; c++) fe10_setting_set((std::string("textures.") + kCats[c]).c_str(), c == kFonts || c == kLabels ? both : packs);
    setOther(*packs == 'h');
    fe10_setting_set("textures.movies", packs);
    if (s != STYLE_ORIGINAL) {
        fe10_setting_set("textures.font_files", "made");
        if (findMod(kSharpFont)) fe10_setting_set((std::string("mods.") + kSharpFont).c_str(), "on");
    }
    if (haveUnits()) setUnits(s != STYLE_ORIGINAL);
    if (findMod(kButtonIcons)) {
        fe10_setting_set((std::string("mods.") + kButtonIcons).c_str(), s == STYLE_ORIGINAL ? "off" : "on");
        fe10_setting_set("textures.buttons", s == STYLE_MODS_MADE ? "mods" : "made");
    }
    if (const int p = *packs == 'h' ? FE10_POINTER_HD : FE10_POINTER_ORIGINAL; havePack() && fe10_pointer_mode() != FE10_POINTER_SYSTEM && fe10_pointer_mode() != p)
        fe10_pointer_set(p);
    static const char* kNames[] = {"remastered", "remastered + mods", "mods + remastered", "original"};
    fprintf(stderr, "fe10: textures -> %s\n", kNames[s]);
}
int textureStyle() {
    const unsigned all = (1u << kLabelArea) - 1, packs = areaMask() & all;
    auto value = [](const char* key) {
        const char* v = fe10_setting(key, "hd");
        return !strcmp(v, "original") ? 2 : !strcmp(v, "mods") ? 1 : 0;
    };
    const int f = value("textures.fonts"), l = value("textures.labels");
    if (findMod(kSharpFont) && ((f != 2 && !madeFonts()) || (l != 2 && !madeLabels()))) return STYLE_CUSTOM;   /* ours switched off */
    if (f != l || (packs && packs != all)) return STYLE_CUSTOM;
    if (!packs) return f == 0 ? STYLE_MADE : f == 2 ? STYLE_ORIGINAL : STYLE_CUSTOM;
    return f == 0 ? STYLE_MADE_MODS : f == 1 ? STYLE_MODS_MADE : STYLE_CUSTOM;
}
/* with the rows that are no textures: units, button icons, mouse pointer (not the computer's) */
int style() {
    const int s = textureStyle();
    if (s == STYLE_CUSTOM) return s;
    if (haveUnits() && unitsOn() == (s == STYLE_ORIGINAL)) return STYLE_CUSTOM;
    if (findMod(kButtonIcons) && buttonSrc() != (s == STYLE_ORIGINAL ? SRC_ORIGINAL : s == STYLE_MODS_MADE ? SRC_MODS : SRC_MADE)) return STYLE_CUSTOM;
    if (const int p = fe10_pointer_mode(); havePack() && p != FE10_POINTER_SYSTEM &&
        p != (s == STYLE_MADE_MODS || s == STYLE_MODS_MADE ? FE10_POINTER_HD : FE10_POINTER_ORIGINAL)) return STYLE_CUSTOM;
    return s;
}
/* what a "Custom" style is made of, for the way back: "textures.fonts=hd,map....=on,..." */
std::string customState() {
    std::string s = "textures.movies=" + std::string(fe10_setting("textures.movies", "hd"));
    auto add = [&](const std::string& key, const char* v) { s += "," + key + "=" + v; };
    for (int c = 0; c < kNumCats; c++) add(std::string("textures.") + kCats[c], fe10_setting((std::string("textures.") + kCats[c]).c_str(), "hd"));
    for (int a = 0; a < kNumParts; a++) add(std::string("textures.") + kAreas[a].name, areaOn(a) ? "hd" : "original");
    add("textures.font_files", fe10_setting("textures.font_files", "made"));
    add("textures.buttons", fe10_setting("textures.buttons", "made"));
    for (const char* id : {kSharpFont, kButtonIcons, kProps, kBattleModels})
        if (const Mod* m = findMod(id)) add(std::string("mods.") + id, modOn(*m) ? "on" : "off");
    if (haveUnits()) add("map.battle_models_on_map", fe10_setting_bool("map.battle_models_on_map", 1) ? "on" : "off");
    if (const int p = fe10_pointer_mode(); p != FE10_POINTER_SYSTEM) add("input.pointer", p == FE10_POINTER_HD ? "gauntlet" : "original");
    return s;
}
void setCustom(const std::string& s) {
    for (size_t a = 0; a < s.size();) {
        const size_t b = std::min(s.find(',', a), s.size()), e = s.find('=', a);
        if (e < b) {
            const std::string key = s.substr(a, e - a), v = s.substr(e + 1, b - e - 1);
            if (key != "input.pointer") fe10_setting_set(key.c_str(), v.c_str());
            else if (fe10_pointer_mode() != FE10_POINTER_SYSTEM) fe10_pointer_set(v == "original" ? FE10_POINTER_ORIGINAL : FE10_POINTER_HD);
        }
        a = b + 1;
    }
    fprintf(stderr, "fe10: textures -> custom\n");
}
/* everything original; the texture key brings back what was there */
void toOriginal() {
    const int now = style();
    if (textureStyle() != STYLE_ORIGINAL) {
        fe10_setting_set_int("textures.flip_back", now);
        if (now == STYLE_CUSTOM) fe10_setting_set("textures.flip_custom", customState().c_str());
    }
    setStyle(STYLE_ORIGINAL);
}
/* F2: to the original and back to what was there */
void flipAll() {
    if (textureStyle() == STYLE_ORIGINAL) {   /* whatever the units are */
        const int back = fe10_setting_int("textures.flip_back", STYLE_MADE_MODS);
        const std::string own = fe10_setting("textures.flip_custom", "");
        if (back == STYLE_CUSTOM && !own.empty()) return setCustom(own);
        return setStyle(back < 0 || back > STYLE_MODS_MADE ? (int)STYLE_MADE_MODS : back);
    }
    toOriginal();
}
/* a mod of the player's own with textures, switched on */
bool havePack() {
    for (const Mod& m : gMods)
        if (!ownMod(m) && modOn(m)) {
            if (!m.extraDirs.empty()) return true;
            for (int c = 0; c < kNumCats; c++)
                if (!m.catDir[c].empty()) return true;
        }
    return false;
}

/* ---- overlay menu ---- */

/* one settings key as a row of radio buttons (value strings vals[], first = default) */
bool radioRow(const char* label, const char* key, const char* const* vals, const char* const* names, int n,
              const char* const* tips = nullptr, float col = 215.f) {
    std::string cur = fe10_setting(key, vals[0]);
    bool changed = false;
    ImGui::PushID(key);
    ImGui::TextUnformatted(label);
    ImGui::SameLine(col);
    for (int i = 0; i < n; i++) {
        if (i) ImGui::SameLine();
        if (ImGui::RadioButton(names[i], cur == vals[i])) {
            fe10_setting_set(key, vals[i]);
            changed = true;
        }
        if (tips && tips[i] && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tips[i]);
    }
    ImGui::PopID();
    return changed;
}
bool onOff(const char* label, const char* key, const char* tip, int def = 0) {
    bool on = fe10_setting_bool(key, def);
    bool changed = ImGui::Checkbox(label, &on);
    if (changed) fe10_setting_set(key, on ? "on" : "off");
    if (tip && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
    return changed;
}

/* ---- tempo and text (gameplay.cpp; settings [speed] [battle] [text]) ---- */
void tempoMenu(bool& changed) {
    static const char* kF4V[] = {"1", "1.5", "2", "3"};
    static const char* kF4N[] = {"1x", "1.5x", "2x", "3x"};
    changed |= radioRow("Battle scenes", "speed.battle", kF4V, kF4N, 4);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Speed while a full battle scene plays (battle dialogue stays normal).");
    static const char* kF3V[] = {"1", "1.5", "2", "2.5", "3"};
    static const char* kF3N[] = {"1x", "1.5x", "2x", "2.5x", "3x"};
    static const char* kE4V[] = {"1", "2", "3", "5"};
    static const char* kE4N[] = {"1x", "2x", "3x", "5x"};
    changed |= radioRow("Enemy phase", "speed.enemy", kE4V, kE4N, 4);
    changed |= radioRow("EXP and level-up animation", "speed.windows", kF3V, kF3N, 5);
}
void dangerMenu(bool& changed) {
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("Danger zone: %s on the map switches it on or off.", dangerButton().c_str());
    ImGui::PopTextWrapPos();
    static const char* kDcV[] = {"yellow", "green", "pink", "white", "original"};
    static const char* kDcN[] = {"Yellow", "Green", "Pink", "White", "Orange (game)"};
    changed |= radioRow("Danger zone colour", "map.danger_color", kDcV, kDcN, 5);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Colour of the danger zone border and tiles. Enemies you mark one by one stay orange, the "
                          "game's own colour, and lie on top of it.");
}
void mapMenu(bool& changed) {
    changed |= onOff("Hidden items", "map.hidden_items",
                     "Marks tiles with buried treasure (not found yet) with a soft golden glow. "
                     "Spoiler: shows every hidden item in the chapter.", 1);
    changed |= onOff("Always find treasure", "map.treasure_sure",
                     "A unit that waits on a tile with buried treasure always finds it. In the original game "
                     "the search is a random roll and can fail.", 1);
}
void unitMenu(bool& changed) {
    /* key stays in [map] (settings.ini written by older versions keep working) */
    changed |= onOff("Battle models on map", "map.battle_models_on_map",
                     "Draws units on the map with their detailed battle scene models instead of the small "
                     "map models, with the map animations carried over (needs the Battle Models: Map "
                     "Animations mod). Takes effect after a restart.", 1);
    changed |= onOff("Portraits in base menus", "ui.prep_portraits",
                     "Base Items and Skills screens: the unit panel shows the unit's portrait instead of "
                     "the small turning map model.", 1);
}
void textMenu(bool& changed) {
    changed |= onOff("Instant text", "text.instant",
                     "Whole pages appear at once, without pauses (like Text Speed \"Max\").");
    static const char* kAuV[] = {"off", "slow", "normal", "fast"};
    static const char* kAuN[] = {"Off", "Slow", "Normal", "Fast"};
    changed |= radioRow("Auto-advance", "text.auto", kAuV, kAuN, 4);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Pages turn by themselves after a reading pause; long pages wait longer.");
}

/* ---- graphics (settings.ini [graphics]) ----
   resolution = window | 1 | 2 | 3 | 4 | 6 | 8   internal (EFB) resolution: the window's pixels (Retina,
                                          default) or a multiple of the game's 640x480-class
                                          frame buffer; applied live (Aurora VISetFrameBufferScale)
   msaa = 1 | 4                           anti-aliasing, default 4 (WebGPU allows 1 or 4 samples), restart
   anisotropy = 1 | 2 | 4 | 8 | 16        texture filtering, restart
   vsync = on | off                       live
   aspect = stretch | 4:3 | 16:9          screen shape (docs/port/WIDESCREEN.md): stretch and 4:3
                                          switch live; 16:9 changes what the game draws, restart */
constexpr const char* kResVals[] = {"window", "1", "2", "3", "4", "6", "8"};
#ifdef _WIN32
constexpr const char* kResNames[] = {"Window", "1x (Original)", "2x", "3x", "4x", "6x", "8x"};
#else
constexpr const char* kResNames[] = {"Window (Retina)", "1x (Original)", "2x", "3x", "4x", "6x", "8x"};
#endif
constexpr int kNumRes = 7;   /* 6x/8x are above a Retina window: supersampling (the frame is
                                drawn larger and filtered down when shown, smoother edges) */
int resIndex() {
    std::string v = fe10_setting("graphics.resolution", "window");
    for (int i = 0; i < kNumRes; i++)
        if (v == kResVals[i]) return i;
    return 0;
}
int gAppliedRes = -1, gAppliedVsync = -1, gAppliedAspect = -1;
/* VILockAspectRatio: declared by Aurora's vi.h, implemented by
   port/aurora-patches/0001-vi-lock-aspect-ratio.patch. Weak, so an unpatched Aurora still links
   (16:9 then fills the window like "stretch"). */
#pragma weak VILockAspectRatio
#pragma weak VIUnlockAspectRatio
/* the game's widescreen screen is 796x456 virtual pixels squeezed into its 608x456 frame buffer
   (2D x' = 304 + (x - 304) * 608/796, map tiles 32 -> 24.44 px, rJ fn_8007E84C / fn_8007E9BC) */
constexpr int kWideW = 796, kWideH = 456;
int presentAspect() {
    /* what the game draws is fixed at boot: a 16:9 game stays 16:9 and a 4:3 game never gets
       the anamorphic frame until a restart */
    int boot = fe10_aspect_boot();
    if (boot == FE10_ASPECT_16_9) return boot;
    int now = fe10_aspect_setting();
    return now == FE10_ASPECT_16_9 ? boot : now;
}
void applyAspect() {
    int a = presentAspect();
    if (a == gAppliedAspect) return;
    gAppliedAspect = a;
    if (a == FE10_ASPECT_STRETCH) {
        AuroraSetViewportPolicy(AURORA_VIEWPORT_STRETCH);
        if (VIUnlockAspectRatio) VIUnlockAspectRatio();
    } else {
        AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
        if (a == FE10_ASPECT_16_9) {
            if (VILockAspectRatio) VILockAspectRatio(kWideW, kWideH);
            else fprintf(stderr, "fe10: Aurora without VILockAspectRatio (port/aurora-patches): 16:9 fills the window\n");
        } else if (VIUnlockAspectRatio) {
            VIUnlockAspectRatio();
        }
    }
    fprintf(stderr, "fe10: aspect %s\n", a == FE10_ASPECT_16_9 ? "16:9" : a == FE10_ASPECT_4_3 ? "4:3" : "stretch");
}
}
/* graphics.vsync (default on). Not in runs without a window: a hidden one may never get its turn */
extern "C" int fe10_vsync_on(void) {
    static const bool hidden = getenv("FE10_OFFSCREEN") != nullptr;
    return !hidden && fe10_setting_bool("graphics.vsync", 1);
}
namespace {
float gSceneFactor = 1.f;   /* clock factor of the scene's tempo (gameplay.cpp), this frame */
void applyGraphics() {
    applyAspect();
    const std::string crt = fe10_setting("graphics.crt", "off");
    aurora_set_crt(crt == "flat" ? 1 : crt == "curved" ? 2 : 0);
    int r = resIndex();
    if (r != gAppliedRes) {
        VISetFrameBufferScale(r == 0 ? 0.f : (float)atoi(kResVals[r]));
        gAppliedRes = r;
        fprintf(stderr, "fe10: internal resolution %s\n", kResNames[r]);
    }
    /* turbo and fast forward run with vsync off (it would cap them at the display rate) */
    int v = fe10_vsync_on() && !fe10_input_turbo() && !fe10_os_fast() && gSceneFactor <= 1.f ? 1 : 0;
    if (v != gAppliedVsync) {
        aurora_enable_vsync(v != 0);
        gAppliedVsync = v;
    }
}
int gStartMsaa = 1, gStartAniso = 16;

void graphicsMenu(bool& changed) {
    int r = resIndex();
    ImGui::TextUnformatted("Internal resolution");
    for (int i = 0; i < kNumRes; i++) {
        if (i) ImGui::SameLine();
        if (ImGui::RadioButton(kResNames[i], r == i)) {
            fe10_setting_set("graphics.resolution", kResVals[i]);
            changed = true;
        }
    }
    {
        static const char* kAsVals[] = {"stretch", "4:3", "16:9"};
        static const char* kAsNames[] = {"Fill window", "4:3", "16:9 widescreen"};
        int as = fe10_aspect_setting();
        ImGui::TextUnformatted("Aspect ratio");
        ImGui::SameLine(160);
        for (int i = 0; i < 3; i++) {
            if (i) ImGui::SameLine();
            if (ImGui::RadioButton(kAsNames[i], as == i)) fe10_setting_set("graphics.aspect", kAsVals[i]), changed = true;
        }
        if ((as == FE10_ASPECT_16_9) != (fe10_aspect_boot() == FE10_ASPECT_16_9))
            ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "Switching 16:9 on/off takes effect after a restart");
        if (getenv("FE10_ASPECT") && *getenv("FE10_ASPECT"))
            ImGui::TextDisabled("FE10_ASPECT=%s overrides this setting", getenv("FE10_ASPECT"));
    }
    AuroraWindowSize ws = aurora_get_window_size();
    ImGui::TextDisabled("Frame buffer %ux%u, window %ux%u", ws.fb_width, ws.fb_height, ws.native_fb_width, ws.native_fb_height);
    int msaa = fe10_setting_int("graphics.msaa", 4) >= 4 ? 4 : 1;
    ImGui::TextUnformatted("Anti-aliasing");
    ImGui::SameLine(160);
    if (ImGui::RadioButton("Off", msaa == 1)) fe10_setting_set_int("graphics.msaa", 1), changed = true;
    ImGui::SameLine();
    if (ImGui::RadioButton("4x MSAA", msaa == 4)) fe10_setting_set_int("graphics.msaa", 4), changed = true;
    int an = fe10_setting_int("graphics.anisotropy", 16);
    ImGui::TextUnformatted("Texture filter");
    ImGui::SameLine(160);
    static const int kAn[] = {1, 4, 16};
    static const char* kAnN[] = {"Bilinear", "4x aniso.", "16x aniso."};
    for (int i = 0; i < 3; i++) {
        if (i) ImGui::SameLine();
        if (ImGui::RadioButton(kAnN[i], an == kAn[i])) fe10_setting_set_int("graphics.anisotropy", kAn[i]), changed = true;
    }
    if (fe10_setting_int("graphics.msaa", 4) != gStartMsaa || fe10_setting_int("graphics.anisotropy", 16) != gStartAniso)
        ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "Anti-aliasing / texture filter take effect after a restart");
    bool vs = fe10_setting_bool("graphics.vsync", 1) != 0;
    if (ImGui::Checkbox("VSync (prevents tearing; turbo turns it off while active)", &vs)) {
        fe10_setting_set("graphics.vsync", vs ? "on" : "off");
        changed = true;
    }
}

/* top right: turbo as a fast-forward symbol (two triangles, drawn as vectors so it stays sharp
   at any window size), without text */
void turboBadge() {
    if (!fe10_input_turbo()) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImGuiIO& io = ImGui::GetIO();
    float fs = io.DisplaySize.y * 0.03f;
    if (fs < 13.f) fs = 13.f;
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.f, "");
    const float w = ts.y * 1.25f;   /* the two triangles */
    ImVec2 p(io.DisplaySize.x - w - fs, fs * 0.6f);
    dl->AddRectFilled(ImVec2(p.x - fs * 0.45f, p.y - fs * 0.2f), ImVec2(p.x + w + fs * 0.45f, p.y + ts.y + fs * 0.2f),
                      IM_COL32(0, 0, 0, 140), fs * 0.3f);
    const ImU32 col = IM_COL32(255, 230, 120, 255);
    const float h = ts.y * 0.62f, top = p.y + (ts.y - h) * 0.5f, tw = w * 0.5f;
    for (int i = 0; i < 2; i++) {
        const float x = p.x + i * tw;
        dl->AddTriangleFilled(ImVec2(x, top), ImVec2(x + tw, top + h * 0.5f), ImVec2(x, top + h), col);
    }
}

/* crashreport.cpp: after the player chose "Continue" past a memory error, a notice for 10 s
   (with the report folder), then a small badge for the rest of the session */
extern "C" {
int fe10_crash_recovered(void);
unsigned long fe10_crash_skipped(void);
int fe10_crash_new_frame(void);
int fe10_crash_frame_now(void);
const char* fe10_crash_last_report(void);
}
void crashBadge() {
    int n = fe10_crash_recovered();
    if (!n) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImGuiIO& io = ImGui::GetIO();
    float fs = io.DisplaySize.y * 0.026f;
    if (fs < 12.f) fs = 12.f;
    char b[1500];
    bool fresh = fe10_crash_frame_now() - fe10_crash_new_frame() < 600;
    if (fresh)
        snprintf(b, sizeof b,
                 "Memory error skipped (%d so far) - the game may be unstable.\n"
                 "Make a Battle Save in a NEW slot. Report: crash_reports/%s",
                 n, strrchr(fe10_crash_last_report(), '/') ? strrchr(fe10_crash_last_report(), '/') + 1 : fe10_crash_last_report());
    else
        snprintf(b, sizeof b, "Unstable: %d memory error%s skipped", n, n == 1 ? "" : "s");
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.f, b);
    ImVec2 p = fresh ? ImVec2((io.DisplaySize.x - ts.x) * 0.5f, io.DisplaySize.y - ts.y - fs * 1.2f)
                     : ImVec2(fs, io.DisplaySize.y - ts.y - fs * 0.8f);
    dl->AddRectFilled(ImVec2(p.x - fs * 0.5f, p.y - fs * 0.3f), ImVec2(p.x + ts.x + fs * 0.5f, p.y + ts.y + fs * 0.3f),
                      IM_COL32(90, 0, 0, fresh ? 210 : 150), fs * 0.3f);
    dl->AddText(ImGui::GetFont(), fs, p, IM_COL32(255, 210, 160, 255), b);
}

/* FE10_MENU_ONLY=<section>: open only that section of the menu (screenshots of every page) */
bool header(const char* name, bool defaultOpen = true) {
    static const char* only = getenv("FE10_MENU_ONLY");
    if (only && *only) ImGui::SetNextItemOpen(strcmp(only, name) == 0, ImGuiCond_Always);
    return ImGui::CollapsingHeader(name, defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0);
}

void menu() {
    bool open = gMenu.load();
    if (!open || !fe10_gamemenu_classic()) return;
    ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_FirstUseEver);
    {
        ImVec2 ds = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowSize(ImVec2(ds.x * 0.55f > 620.f ? 620.f : ds.x * 0.55f, ds.y * 0.85f), ImGuiCond_FirstUseEver);
        /* at least 60% of the window high and 520 wide (an older imgui.ini may remember less) */
        ImGui::SetNextWindowSizeConstraints(ImVec2(ds.x < 520.f ? ds.x : 520.f, ds.y * 0.6f), ImVec2(FLT_MAX, FLT_MAX));
    }
    if (ImGui::Begin("FE10 Mods", &open)) {
        bool changed = false;
        if (ImGui::Button("Back to the game-style menu")) fe10_gamemenu_set_classic(0);
        ImGui::SameLine();
        ImGui::TextDisabled("Controller: %s, keyboard: %s", fe10_input_bind_text(FE10_ACT_MENU, 1).c_str(), fe10_input_key_name(FE10_ACT_MENU).c_str());
        if (header("Graphics")) graphicsMenu(changed);
        if (header("Textures")) {
            for (int c = 0; c < kNumCats; c++) {
                int v = catOn(c) ? 1 : 0;
                bool set = false;
                ImGui::TextUnformatted(kCatNames[c]);
                ImGui::SameLine(200);
                ImGui::PushID(c);
                if (ImGui::RadioButton("Original", v == 0)) v = 0, set = true;
                ImGui::SameLine();
                if (ImGui::RadioButton("HD", v == 1)) v = 1, set = true;
                ImGui::PopID();
                if (set) fe10_setting_set((std::string("textures.") + kCats[c]).c_str(), v ? "hd" : "original");
                if (set && c == kOther) setOther(v != 0);   /* its parts: page "Customize Textures" */
                changed |= set;
            }
            ImGui::TextDisabled("F2: switch everything between Original and HD (key under Controls)");
            /* button-icons mod (tools/mods/button_icons): own switch + variant, both live */
            const Mod* bi = nullptr;
            for (const Mod& m : gMods)
                if (m.id == kButtonIcons) bi = &m;
            ImGui::TextUnformatted("Button icons");
            if (!bi) {
                ImGui::SameLine(200);
                ImGui::TextDisabled("Original (mod \"%s\" not installed)", kButtonIcons);
            } else {
                std::string cur = modOn(*bi) ? wantVariant(*bi) : "";
                ImGui::PushID(kButtonIcons);
                ImGui::Indent();
                if (ImGui::RadioButton("Original", cur.empty())) fe10_setting_set("mods.button-icons", "off"), changed = true;
                for (const std::string& v : bi->variants) {
                    ImGui::SameLine();
                    if (ImGui::RadioButton(v.c_str(), cur == v)) {
                        fe10_setting_set("mods.button-icons", "on");
                        fe10_setting_set("mods.button-icons.variant", v.c_str());
                        changed = true;
                    }
                }
                ImGui::TextDisabled("Icons follow the default bindings (Controls page)");
                ImGui::Unindent();
                ImGui::PopID();
            }
        }
        if (header("Mods")) {
            mapMenu(changed);
            unitMenu(changed);
            ImGui::Separator();
            if (gMods.empty()) ImGui::TextDisabled("No mods in %s", gModsDir.c_str());
            for (Mod& m : gMods) {
                bool on = modOn(m);
                if (ImGui::Checkbox(modLabel(m).c_str(), &on)) {
                    fe10_setting_set(("mods." + m.id).c_str(), on ? "on" : "off");
                    changed = true;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%zu/%zu/%zu/%zu/%zu", m.files[0], m.files[1], m.files[2], m.files[3], m.files[4]);
                if (!m.description.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", m.description.c_str());
                if (!m.variants.empty()) {
                    std::string cur = wantVariant(m);
                    ImGui::Indent();
                    ImGui::PushID(m.id.c_str());
                    for (size_t vi = 0; vi < m.variants.size(); vi++) {
                        const std::string& v = m.variants[vi];
                        const std::string& lab = vi < m.labels.size() && !m.labels[vi].empty() ? m.labels[vi] : v;
                        if (ImGui::RadioButton(lab.c_str(), cur == v)) {
                            fe10_setting_set(("mods." + m.id + ".variant").c_str(), v.c_str());
                            changed = true;
                        }
                        ImGui::SameLine();
                    }
                    ImGui::NewLine();
                    if (m.hasFiles) ImGui::TextDisabled("Replaced game files switch after a restart");
                    ImGui::PopID();
                    ImGui::Unindent();
                }
            }
            {
                char why[1024] = "";
                bool can = fe10_bmgen_available(why, sizeof why) != 0 && gGenState != 1;
                if (can && fe10_modbuild_models()) can = false, snprintf(why, sizeof why, "The battle models are already being built.");
                ImGui::BeginDisabled(!can);
                if (ImGui::Button(findMod(kBattleModels) ? "Regenerate Battle Models" : "Generate Battle Models")) {
                    if (fe10_bmgen_start()) gGenState = 1, gGenStatus = "Generating battle models: starting ...";
                }
                ImGui::EndDisabled();
                if (!gGenStatus.empty()) ImGui::TextDisabled("%s", gGenStatus.c_str());
                else if (!can && gGenState != 1) ImGui::TextDisabled("%s", why);
            }
            if (std::string l = fe10_modbuild_rebuild(nullptr); !l.empty() && ImGui::Button((l + "...").c_str())) fe10_modbuild_show(FE10_WIN_REBUILD);
            if (ImGui::Button("Set Mod Folder...")) fe10_modbuild_show(FE10_WIN_FOLDER);
            ImGui::SameLine();
            if (ImGui::Button(fe10_modbuild_have_pack() ? "Regenerate HD Pack..." : "Generate HD Pack...")) fe10_modbuild_show(FE10_WIN_PACK);
            if (!gPackStatus.empty()) ImGui::TextDisabled("%s", gPackStatus.c_str());
            if (ImGui::Button("Rescan mods folder")) {
                rescanMods();
                changed = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Open mods folder")) fe10_texpack_open_mods_dir();
            ImGui::Separator();
            dangerMenu(changed);
        }
        if (header("Speed")) {
            fe10_input_speed_menu();
            ImGui::Separator();
            tempoMenu(changed);
            textMenu(changed);
        }
        {   /* FE10_MENU=rewind: scroll to this section once (screenshots) */
            static int sScroll = getenv("FE10_MENU") && strcmp(getenv("FE10_MENU"), "rewind") == 0 ? 3 : 0;
            if (sScroll > 0 && --sScroll == 0) ImGui::SetScrollHereY(0.05f);
        }
        if (header("Rewind and Checkpoints")) {
            fe10_rewind_menu();
            ImGui::Separator();
            fe10_checkpoint_menu();
        }
        /* FE10_MENU=2: start with the input page open (screenshots) */
        static bool sOpenInput = getenv("FE10_MENU") && atoi(getenv("FE10_MENU")) == 2;
        if (sOpenInput) ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (header("Controls", false)) fe10_input_menu();
        if (header("Game rules", false)) {
            static const char* kLvVals[] = {"original", "fixed", "max"};
            static const char* kLvNames[] = {"Random (original)", "Average", "Maximum"};
            static const char* kLvTips[] = {
                "As in the game: one roll per stat against its growth rate.",
                "Fixed, no randomness: each stat rises as often as its growth rate gives on average "
                "(40% = about every second or third level). The same unit always gets the same stats.",
                "Every stat with a growth rate above 0 rises on every level-up."};
            int lv = fe10_levelup_mode();
            ImGui::TextUnformatted("Level-ups");
            ImGui::SameLine(160);
            for (int i = 0; i < 3; i++) {
                if (i) ImGui::SameLine();
                if (ImGui::RadioButton(kLvNames[i], lv == i)) fe10_setting_set("rules.levelups", kLvVals[i]), changed = true;
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kLvTips[i]);
            }
            ImGui::TextDisabled("Stat caps and the bonus EXP rules still apply");
            changed |= onOff("Unlock Hard mode", "rules.unlock_hard",
                             "Hard can be chosen when starting a new game. In the original it is locked "
                             "until the game was cleared on Normal. Save files are not changed.", 1);
        }
#if !defined(FE10_IOS)
        if (header("Updates", false)) fe10_update_menu();
#endif
        if (header("Touch", false)) fe10_touch_menu();
#if !defined(FE10_IOS)
        if (header("Saves", false)) fe10_saves_menu();
#endif
        if (changed) {
            fe10_settings_save();
            gDirty = true;
        }
    }
    ImGui::End();
    if (!open) gMenu = false;
}
} // namespace

extern "C" {
void fe10_mods_init(void) {
    fe10_settings_load();
    scan();
    if (getenv("FE10_MENU")) gMenu = true; /* open the menu at start (tests, screenshots) */
    /* FE10_PRINT_WINID=1: the macOS window number, for `screencapture -l N` (captures only this
       window, including the overlay and MSAA output, which FE10_SHOT cannot read back) */
#if defined(__APPLE__) && !defined(FE10_IOS)
    if (getenv("FE10_PRINT_WINID"))
        if (SDL_Window* w = aurora_get_window())
            if (void* nsw = SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr))
            {
                /* [nsw windowNumber] without the ObjC headers (their BOOL clashes with the SDK's) */
                auto reg = (void* (*)(const char*))dlsym(RTLD_DEFAULT, "sel_registerName");
                auto send = (long (*)(void*, void*))dlsym(RTLD_DEFAULT, "objc_msgSend");
                if (reg && send) fprintf(stderr, "fe10: window number %ld\n", send(nsw, reg("windowNumber")));
            }
#endif
    gInit = true;
    gDirty = true;
}
void fe10_mods_event(const void* ev) {
    (void)ev;   /* hotkeys (menu F1, texture flip F2) are input actions now (input.cpp) */
}
void fe10_mods_flip_textures(void) { gFlip = true; }
int fe10_mods_msaa(void) { return gStartMsaa; }
void fe10_mods_gfx_config(void* c) {
    AuroraConfig* cfg = (AuroraConfig*)c;
    gStartMsaa = fe10_setting_int("graphics.msaa", 4) >= 4 ? 4 : 1;
    gStartAniso = fe10_setting_int("graphics.anisotropy", 16);
    if (gStartAniso < 1) gStartAniso = 1;
    if (gStartAniso > 16) gStartAniso = 16;
    if (const char* m = getenv("FE10_MSAA")) gStartMsaa = atoi(m) >= 4 ? 4 : 1;
    else if (getenv("FE10_SHOT")) gStartMsaa = 1;   /* no screenshots with anti-aliasing (docs/port/MODS.md) */
    cfg->msaa = (uint32_t)gStartMsaa;
    cfg->maxTextureAnisotropy = (uint16_t)gStartAniso;
    cfg->vsync = fe10_vsync_on() && !getenv("FE10_FAST");
}
extern "C" void fe10_watchdog_tick(void);   /* os_min.cpp */
/* one log line per window size: logical size, pixels drawn, pixel density, display scale and mode
   (HiDPI check: a 4K screen at 250 % must render at its physical pixels, not the logical ones) */
static void logWindowSize(void) {
    SDL_Window* w = aurora_get_window();
    if (!w) return;
    int lw = 0, lh = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(w, &lw, &lh);
    SDL_GetWindowSizeInPixels(w, &pw, &ph);
    static int lastPw = -1, lastPh = -1, n;
    if ((pw == lastPw && ph == lastPh) || n >= 20) return;
    lastPw = pw, lastPh = ph, n++;
    const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(w));
    fprintf(stderr, "fe10: window %dx%d, %dx%d pixels (density %.2f, display scale %.2f, display %dx%d, %s, %s)\n", lw, lh, pw, ph,
            SDL_GetWindowPixelDensity(w), SDL_GetWindowDisplayScale(w), dm ? dm->w : 0, dm ? dm->h : 0,
            (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) ? "fullscreen" : "window", SDL_GetCurrentVideoDriver());
}

static void restartCheck(void);
static void restartNote(bool ui);
void fe10_mods_frame(void) {
    fe10_watchdog_tick();
    logWindowSize();
    if (!gInit) return;
    /* FE10_TEX_FLIP=N[,M..]: press F2 at these frames (tests without a keyboard) */
    static int frame;
    static const char* flipAt = getenv("FE10_TEX_FLIP");
    ++frame;
    for (const char* p = flipAt; p && *p;) {
        if (atoi(p) == frame) gFlip = true;
        p = strchr(p, ',');
        if (p) p++;
    }
    if (gFlip.exchange(false)) {
        flipAll();
        fe10_settings_save();
        gDirty = true;
    }
    /* Aurora opens an ImGui frame only when it presents an XFB; never call ImGui outside it */
    /* render skipping (gx_aurora.cpp): the ImGui frame of the last drawn frame stays open; draw it once */
    bool ui = ImGui::GetCurrentContext() && GImGui->WithinFrameScope && !fe10_gfx_skipping();
    static bool sReported;
    if (getenv("FE10_MENU") && !sReported && frame > 300) {
        fprintf(stderr, "fe10: imgui %s\n", ui ? "frame active" : (ImGui::GetCurrentContext() ? "no frame" : "no context"));
        sReported = true;
    }
    /* FE10_SET_AT="F:section.key=value;...": change a setting at frame F (tests of live switches) */
    for (const char* p = getenv("FE10_SET_AT"); p && *p;) {
        const char* c = strchr(p, ':');
        const char* e = strchr(p, ';');
        if (!e) e = p + strlen(p);
        if (c && c < e && atoi(p) == frame) {
            std::string kv(c + 1, e);
            size_t q = kv.find('=');
            if (q != std::string::npos && kv.substr(0, q) == "textures.hd_folder") {
                loadHdFolder(kv.substr(q + 1));   /* like a folder picked in "Set Mod Folder" */
            } else if (q != std::string::npos) {
                fe10_setting_set(kv.substr(0, q).c_str(), kv.substr(q + 1).c_str());
                fprintf(stderr, "fe10: frame %d set %s\n", frame, kv.c_str());
                gDirty = true; /* mod and texture switches apply like a menu change */
            }
        }
        p = *e ? e + 1 : e;
    }
    {   /* battle model generator (modtools.cpp) */
        char b[1024];
        if (gGenState == 1 && frame % 15 == 0) {
            int g = fe10_bmgen_poll(b, sizeof b);
            gGenStatus = b;
            gGenState = g == 1 ? 1 : 0;
            if (g == 2) rescanMods();
        }
    }
    fe10_update_frame();   /* update.cpp: confirms a new version, installs a downloaded one */
    fe10_input_frame();
    gSceneFactor = fe10_gameplay_frame();
    if (fe10_leave_skipping()) gSceneFactor = 8.f;   /* a checkpoint waits in black for the end of a battle */
    fe10_input_set_scene_speed(gSceneFactor);
    fe10_rewind_ui_frame(ui);
    fe10_saves_frame();
    {   /* the button icons follow the device in use */
        const Mod* bi = findMod(kButtonIcons);
        const std::string v = bi && modOn(*bi) ? wantVariant(*bi) : "";
        static std::string was;
        if (v != was) was = v, gDirty = true;
        /* the port's own hints: a controller chosen in the menu, else the one in use */
        fe10_keyicons_source(v.empty() ? "" : gModsDir + "/" + kButtonIcons, v.empty() ? "" : v == "Keyboard" ? fe10_input_pad_style() : v, !gPackButtons);
        fe10_keyicons_frame(v.empty() || gPackButtons ? "" : gModsDir + "/" + kButtonIcons + "/Keyboard", v == "Keyboard" ? "" : v);
    }
    fe10_hud_frame(ui);
    fe10_gamemenu_frame(ui);
    applyGraphics();
    if (ui) menu();
    if (ui) fe10_modbuild_frame();   /* "Generate HD Pack", "Set Mod Folder" ... window (modbuild.cpp) */
    if (ui) turboBadge();
    if (ui) crashBadge();
    if (ui) fe10_touch_draw();   /* touch overlay (touch.cpp), above the game and the menu */
    if (gDirty.exchange(false)) apply(), restartCheck();
    restartNote(ui);
}
int fe10_mods_menu_open(void) { return gMenu.load() || fe10_modbuild_open(); }
void fe10_mods_menu_toggle(void) { gMenu = !gMenu.load(); }
}

/* modbuild.cpp: the HD texture folder chosen on the setup page or in its window ("" = none) */
void fe10_mods_hd_folder_set(const char* path) {
    if (path && *path && gInit) {
        loadHdFolder(path);
        return;
    }
    fe10_setting_set("textures.hd_folder", path ? path : "");
    if (path && *path) fe10_setting_set((std::string("mods.") + kHdFolder).c_str(), "on");
    fe10_settings_save();
    if (gInit) rescanMods();
}

/* ---------------- game-style menu (gamemenu.cpp): pages owned by the mod layer ---------------- */

std::string fe10_mods_find_texture(const std::string& key, int cat) {
    if (cat < 0 || cat >= kNumCats) cat = kOther;
    /* "tex1_40x40_<hash>...": what its area shows, whatever folder of a pack it is in */
    int area = -1;
    uint64_t hash = 0;
    if (const size_t a = key.find('_'), b = key.find('_', a + 1); b != std::string::npos) hash = strtoull(key.c_str() + b + 1, nullptr, 16), area = areaOf(hash);
    const Mod* best = nullptr;
    std::string hit;
    for (const Mod& m : gMods) {
        std::string want = wantDir(m, cat);
        if (want.empty() || (byArea(m, cat) && area >= 0 && !(packMask() >> area & 1)) || (dropsButtons(m) && gButtonHashes.count(hash))) continue;
        if (best && priority(m, cat) <= priority(*best, cat)) continue;
        std::vector<std::string> dirs;
        bool hd = want.size() > 3 && want.compare(want.size() - 3, 3, "|hd") == 0;
        if (!hd) dirs.push_back(want);
        else if (!m.catDir[cat].empty()) dirs.push_back(m.catDir[cat]);
        if (hd && cat == kOther) dirs.insert(dirs.end(), m.extraDirs.begin(), m.extraDirs.end());
        for (const std::string& d : dirs) {
            std::string p = d + "/" + key + ".png";
            struct stat st;
            if (stat(p.c_str(), &st) == 0) {
                best = &m;
                hit = p;
                break;
            }
        }
    }
    return hit;
}

extern "C" void fe10_mods_settings_changed(void) { gDirty = true; }
extern "C" int fe10_present_aspect(void) { return presentAspect(); }
/* graphics.black_borders: black instead of the ornamental side panels of the game's 4:3 scenes (rK fn_800D363C) */
extern "C" int fe10_black_side_borders(void) { return fe10_setting_bool("graphics.black_borders", 0); }

/* units on the map with battle models: their mod and the switch */
static bool unitModels(void) { return findMod(kBattleModels) && fe10_setting_bool("map.battle_models_on_map", 1); }

/* ---- "Restart the game ...": settings that are only read at the start ----
   What the running game was started with, and what the settings say now (restartCheck). */
static std::map<std::string, std::string> gRestartStart, gRestartNow;
static const char* const kRestartAll = "Restart the game for all changes to take effect.";
static std::string restartAt(const std::map<std::string, std::string>& m, const std::string& k) {
    const auto it = m.find(k);
    return it == m.end() ? std::string() : it->second;
}
static bool restartPending(const std::string& k) { return restartAt(gRestartNow, k) != restartAt(gRestartStart, k); }
/* a setting of the battle models: only when they are there before and after, else "Units on the map" says it */
static bool unitPending(const char* k) { return !restartAt(gRestartNow, k).empty() && !restartAt(gRestartStart, k).empty() && restartPending(k); }
static bool unitsPending(void) { return restartPending("units") || restartPending(std::string("mod ") + kBattleModels) || restartPending(std::string("mod ") + kProps); }
/* the line below a row whose change waits for a restart; it stays until the setting is back to what runs */
static void restartLine(GRow& g, bool pending, const char* text = "Restart the game for this change to take effect.") {
    if (pending) g.note = text;
}

void fe10_rows_graphics(GRows& r) {
    r.push_back(grow_choice_more("Internal resolution", "graphics.resolution", {kResVals, kResVals + 5}, {kResNames, kResNames + 5},
                                 "How sharp the 3D picture is drawn. Window = your screen's pixels.", "window",
                                 {{"6", "6x"}, {"8", "8x"}}));
    r.back().names[0] = "Window";
    r.push_back(grow_choice("Aspect ratio", "graphics.aspect", {"16:9", "4:3", "stretch"}, {"16:9", "4:3", "Fill window"},
                            "16:9 is the game's own widescreen mode. Switching 16:9 on or off needs a restart."));
    r.back().cur = fe10_aspect_setting() == FE10_ASPECT_16_9 ? 0 : fe10_aspect_setting() == FE10_ASPECT_4_3 ? 1 : 2;
    restartLine(r.back(), restartPending("aspect"));
    GRow side = grow_toggle("Side pattern", "graphics.black_borders",
                            "Conversations and other 4:3 scenes: the ornamental panels at the left and right. Off: black "
                            "(looks better on OLED screens). Only with 16:9.");
    side.cur = !side.cur;   /* the setting says the opposite */
    side.set = [set = side.set](int v) { set(!v); };
    side.enabled = fe10_aspect_setting() == FE10_ASPECT_16_9;
    side.indent = 1;
    r.push_back(side);
    r.push_back(grow_choice("CRT filter", "graphics.crt", {"off", "flat", "curved"}, {"Off", "Flat monitor", "Curved TV"},
                            "The picture as on a tube screen. This menu stays sharp.", "off"));
    r.push_back(grow_choice("Anti-aliasing", "graphics.msaa", {"1", "4"}, {"Off", "4x MSAA"},
                            "Smoother edges of the 3D models (restart needed). This and Unit shadows cost the most performance: "
                            "turn them off first if it runs slowly.", "4"));
    restartLine(r.back(), restartPending("msaa"));
    r.push_back(grow_choice("Texture filter", "graphics.anisotropy", {"1", "4", "16"}, {"Bilinear", "4x", "16x"},
                            "Keeps textures sharp at flat angles (restart needed).", "16"));
    restartLine(r.back(), restartPending("anisotropy"));
    const bool units = unitModels();
    r.push_back(grow_toggle("Unit shadows", "map.battle_models_shadow",
                            "The shadow has the unit's own shape, not a round spot. This and Anti-aliasing cost the most "
                            "performance: turn them off first if it runs slowly.", 1));
    r.back().enabled = units;
    r.push_back(grow_toggle("Unit lighting", "map.battle_models_light",
                            "Light from the side gives the battle models on the map more form.", 1));
    r.back().enabled = units;
    r.push_back(grow_toggle("VSync", "graphics.vsync", "Prevents tearing. Turbo turns it off while it is active.", 1));
    r.push_back(grow_toggle("Start in fullscreen", "graphics.fullscreen", "The game starts in fullscreen (" + fe10_input_key_name(FE10_ACT_FULLSCREEN) + " switches during play).", 1));
}

/* "Generate / Regenerate Battle Models" (modtools.cpp runs tools/mods/build_battle_models.py) */
static void fe10_rows_bmgen(GRows& r, bool have) {
    char why[1024] = "";
    bool can = fe10_bmgen_available(why, sizeof why) != 0;
    if (can && fe10_modbuild_models()) can = false, snprintf(why, sizeof why, "The battle models are already being built.");
    GRow g = grow_action(have ? "Regenerate Battle Models" : "Generate Battle Models", [] {
        if (gGenState == 1) return;
        if (fe10_bmgen_start()) gGenState = 1, gGenStatus = "Generating battle models: starting ...";
        else {
            char b[1024] = "";
            fe10_bmgen_poll(b, sizeof b);
            gGenStatus = b;
        }
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, can ? std::string(have ? "Builds the animations of all battle models again" : "Builds the animations of all battle models")
                 + " from your game files. Up to 5 minutes on slower computers. Restart the game afterwards."
           : std::string(why));
    g.enabled = can && gGenState != 1;
    r.push_back(g);
    if (!gGenStatus.empty())
        r.push_back(grow_info(gGenStatus, gGenStatus.compare(0, 18, "Generating failed:") == 0 || gGenStatus.compare(0, 17, "Generating failed") == 0));
}

/* a mod with variants as one choice: Off, then its variants (button icons, sharp fonts) */
static GRow modChoice(const Mod& m, const std::string& label, const std::string& help) {
    GRow row;
    row.kind = GRow::Choice;
    row.label = label;
    row.names = {"Off"};
    std::vector<std::string> vals = {""};
    std::string cur = !modOn(m) ? "" : autoIcons(m) ? "auto" : wantVariant(m);
    if (m.id == kButtonIcons) row.names.push_back("Automatic"), vals.push_back("auto");
    for (size_t i = 0; i < m.variants.size(); i++) {
        row.names.push_back(i < m.labels.size() && !m.labels[i].empty() ? m.labels[i] : m.variants[i]);
        vals.push_back(m.variants[i]);
    }
    if (m.variants.empty()) row.names.push_back("On"), vals.push_back("on");
    for (size_t i = 0; i < vals.size(); i++)
        if (vals[i] == cur || (i == 1 && m.variants.empty() && modOn(m))) row.cur = (int)i;
    std::string id = m.id;
    bool variants = !m.variants.empty();
    row.set = [id, vals, variants](int i) {
        if (i <= 0) fe10_setting_set(("mods." + id).c_str(), "off");
        else {
            fe10_setting_set(("mods." + id).c_str(), "on");
            if (variants) fe10_setting_set(("mods." + id + ".variant").c_str(), vals[i].c_str());
        }
        fe10_settings_save();
        gDirty = true;
    };
    row.help = help;
    return row;
}

/* a window of modbuild.cpp */
static GRow buildRow(const std::string& label, int win, const std::string& help) {
    return grow_action(label, [win] {
        fe10_modbuild_show(win);
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, help);
}
bool fe10_textures_outdated(void) { return !fe10_modbuild_rebuild(nullptr).empty(); }

void fe10_rows_textures(GRows& r) {
    GRow s;
    s.kind = GRow::Choice;
    s.label = "Style";
    /* without a pack (or without anything of ours) two names say it all */
    const bool made = findMod(kSharpFont) || findMod(kButtonIcons) || haveUnits(), packs = havePack();
    std::vector<int> v;
    if (made && packs) s.names = {"Remastered", "Remastered + Mods", "Mods + Remastered", "Original"}, v = {STYLE_MADE, STYLE_MADE_MODS, STYLE_MODS_MADE, STYLE_ORIGINAL};
    else s.names = {made ? "Remastered" : "Mods", "Original"}, v = {STYLE_MADE_MODS, STYLE_ORIGINAL};
    int now = style();
    if (v.size() == 2 && now < STYLE_ORIGINAL) now = STYLE_MADE_MODS;
    s.cur = (int)(std::find(v.begin(), v.end(), now) - v.begin());
    if (s.cur == (int)v.size()) s.names.push_back("Custom");
    if (!made && !packs) s.cur = 1, s.enabled = false;
    s.set = [v](int i) {
        if (i >= (int)v.size()) return;
        v[i] == STYLE_ORIGINAL ? toOriginal() : setStyle(v[i]);
        fe10_settings_save();
        gDirty = true;
    };
    s.help = std::string("Everything at once: units, textures, fonts, movies. ") +
             (made && packs ? "Remastered: made from your game. Mods: from your mod folder. The first one wins. Key: "
              : made ? "Remastered: made from your game. Key: " : "Mods: from your mod folder. Key: ") +
             fe10_input_bind_text(FE10_ACT_TEXFLIP, 0) + ".";
    restartLine(s, unitsPending() || restartPending("fonts"), kRestartAll);
    r.push_back(s);
    r.push_back(grow_section("Customize...", "Customize Textures", "Remastered, mods or original for maps, menus, fonts, button icons and the rest, one by one."));
    r.push_back(grow_section("Unit settings...", "Unit Settings", "The battle models that stand for the units on the map: size, weapons, motions."));
    bool pack = false;   /* switched on the Mods page */
    for (const Mod& m : gMods) pack |= isTexPack(m) && modOn(m);
    if (!pack) r.push_back(grow_info("No HD texture pack is on (page Mods)."));
    r.push_back(buildRow("Mod folder...", FE10_WIN_FOLDER, "Choose or remove the folder with your HD texture pack or your Blu-ray."));
    if (!gPackStatus.empty()) r.push_back(grow_info(gPackStatus, true));
    std::string what;
    if (std::string l = fe10_modbuild_rebuild(&what); !l.empty())
        r.push_back(buildRow(l + "...", FE10_WIN_REBUILD, "Made by an older version: " + what + ". This version makes " +
                                 (what.find(", ") == std::string::npos ? "a better one." : "better ones.")));
    r.push_back(buildRow(fe10_modbuild_have_pack() ? "Regenerate HD Pack..." : "Generate HD Pack...", FE10_WIN_PACK,
                         "Battle models, sharp fonts, button icons and other improved 3D models, made from your game."));
}

/* a mod of the player's own, switched on, with letters for the game's fonts */
static bool havePackFonts() {
    for (const Mod& m : gMods)
        if (!ownMod(m) && modOn(m) && !m.catDir[kFonts].empty()) return true;
    return false;
}
/* looked at after every change (menu, Style, texture key). A new setting that is only read at the start
   belongs in here, and restartLine() at its row */
static std::map<std::string, std::string> restartState(void) {
    std::map<std::string, std::string> s;
    s["aspect"] = fe10_aspect_setting() == FE10_ASPECT_16_9 ? "wide" : "";   /* 4:3 and stretch switch live */
    s["msaa"] = fe10_setting_int("graphics.msaa", 4) >= 4 ? "4" : "1";
    s["anisotropy"] = std::to_string(fe10_setting_int("graphics.anisotropy", 16));
    const Mod* bm = findMod(kBattleModels);
    if (bm && fe10_setting_bool("map.battle_models_on_map", 1)) {
        s["units"] = "on";
        s["scale"] = fe10_setting("map.battle_models_scale", "1.8");
        s["weapons"] = fe10_setting_bool("map.battle_models_show_weapons", 1) ? "on" : "off";
        s["motions"] = !strcmp(fe10_setting("map.battle_models_motions", "map"), "battle") || !modOn(*bm) ? "battle" : "map";
    }
    /* the font files (dvd_rvl.cpp applyOverlay) */
    if (madeFonts() && strcmp(fe10_setting("textures.fonts", "hd"), "original") && (strcmp(fe10_setting("textures.fonts", "hd"), "mods") || !havePackFonts()))
        s["fonts"] = "made";
    for (const Mod& m : gMods)   /* replaced game files */
        if (m.hasFiles && m.id != kSharpFont && modOn(m)) s["mod " + m.id] = "on " + std::string(fe10_mod_variant(gModsDir.c_str(), m.id.c_str()));
    return s;
}
static int gRestartNote = -1;   /* the window on the map (texture key): frames it has been shown, -1 = not */
static void restartCheck(void) {
    const std::map<std::string, std::string> now = restartState();
    static bool first = true;
    if (first) first = false, gRestartStart = gRestartNow = now;
    if (now == gRestartNow) return;
    std::string what;
    for (const auto* m : {&now, (const std::map<std::string, std::string>*)&gRestartNow})   /* changed just now, and not back to what runs */
        for (const auto& [k, v] : *m)
            if (restartAt(now, k) != restartAt(gRestartNow, k) && restartAt(now, k) != restartAt(gRestartStart, k) && what.find(k + ";") == std::string::npos) what += k + ";";
    gRestartNow = now;
    if (!what.empty()) gRestartNote = 0, fprintf(stderr, "fe10: restart needed for %s\n", what.c_str());
    else if (now == gRestartStart) gRestartNote = -1;
}
static void restartNote(bool ui) {
    if (gMenu.load()) gRestartNote = -1;   /* the menu has a line below the changed row */
    if (gRestartNote < 0) return;
    if (ui) fe10_gamemenu_message(kRestartAll, gRestartNote, true);
    if (++gRestartNote >= 270) gRestartNote = -1;
}
/* page "Customize Textures": key = [textures] <key> */
static GRow texRow(const char* label, const char* key, const std::string& help) {
    int a = 0;
    while (a < kNumAreas && strcmp(kAreas[a].name, key)) a++;
    GRow g = grow_choice(label, (std::string("textures.") + key).c_str(), {"hd", "original"}, {"Mods", "Original"}, help);
    if (a < kNumAreas) g.cur = areaOn(a) ? 0 : 1;
    if (!havePack()) g.cur = 1, g.enabled = false, g.help += " Your mod folder has no textures.";
    return g;
}
/* Remastered, Original or Mods (SRC_*) */
static GRow srcRow(const char* label, int src, bool packs, std::function<void(int)> set, const std::string& help) {
    GRow g;
    g.kind = GRow::Choice;
    g.label = label;
    g.names = {"Remastered", "Original", "Mods"};
    g.cur = src == SRC_MADE ? 0 : src == SRC_ORIGINAL || !packs ? 1 : 2;
    g.set = [set](int v) {
        set(v == 0 ? SRC_MADE : v == 1 ? SRC_ORIGINAL : SRC_MODS);
        fe10_settings_save();
        gDirty = true;
    };
    g.help = help + " Mods: from your mod folder, Remastered for what is missing there.";
    return g;
}
static const char* srcName(int src) { return src == SRC_MADE ? "hd" : src == SRC_MODS ? "mods" : "original"; }
/* the mod holds the fonts and the lettering: switched on for the one, the other stays as it is */
static void sharpFontOn(bool forFonts) {
    if (const Mod* m = findMod(kSharpFont); !m || modOn(*m)) return;
    const char* other = forFonts ? "textures.labels" : "textures.fonts";
    if (!strcmp(fe10_setting(other, "hd"), "hd")) fe10_setting_set(other, havePack() ? "mods" : "original");
    if (!forFonts) fe10_setting_set("textures.font_files", "game");
    fe10_setting_set((std::string("mods.") + kSharpFont).c_str(), "on");
}
/* the size of a pointer in percent */
static GRow sizeRow(const char* key, const char* help) {
    std::vector<std::string> v, n;
    for (int p = 60; p <= 200; p += 20) v.push_back(std::to_string(p)), n.push_back(v.back() + " %");
    GRow g = grow_choice("Size", key, v, n, help, "100");
    g.indent = 1;
    return g;
}
static GRow pointerSizeRow(void) {
    GRow g = sizeRow("input.pointer_size", "How large the gauntlet is as the mouse pointer.");
    g.set = [](int i) { fe10_pointer_set_size(60 + 20 * i); };
    g.enabled = fe10_pointer_mode() != FE10_POINTER_SYSTEM;
    return g;
}
void fe10_rows_customize(GRows& r) {
    r.push_back(texRow("Maps", "maps", "Ground, houses, trees and sky of the maps."));
    r.push_back(texRow("Battle arenas", "arenas", "The places where the battle scenes are fought."));
    {   /* key stays in [map] (older settings.ini files keep working); one switch: the models with their map
           animations and the rounder map objects (the mods) */
        GRow g = grow_choice("Units on the map", "map.battle_models_on_map", {"on", "off"}, {"Remastered", "Original"},
                             "Remastered: the detailed models of the battle scenes, and rounder barrels, wheels and columns (restart needed). "
                             "More under Unit settings.", "on");
        g.cur = unitsOn() ? 0 : 1;
        if (haveUnits())
            g.set = [](int v) {
                setUnits(v == 0);
                fe10_settings_save();
                gDirty = true;
            };
        else g.enabled = false, g.cur = 1, g.help = "The battle models are not made yet: Textures > Generate HD Pack.";
        restartLine(g, unitsPending());
        r.push_back(g);
    }
    r.push_back(texRow("Menus and windows", "menus", "Windows, backgrounds and other pictures of the menus."));
    r.push_back(texRow("Menu pointer", "pointer", "The gauntlet that points at the entries of the menus."));
    r.push_back(sizeRow("ui.pointer_size", "How large the gauntlet of the menus is. It points at the same place."));
    {
        GRow g;
        g.kind = GRow::Choice;
        g.label = "Mouse pointer";
        g.names = {"Mods", "Original", "Computer"};
        g.cur = fe10_pointer_mode();
        const int first = havePack() ? 0 : 1;   /* without a pack both gauntlets are the game's */
        if (first) g.names.erase(g.names.begin()), g.cur = std::max(0, g.cur - 1);
        g.set = [first](int v) { fe10_pointer_set(v + first); };
        g.help = std::string(first ? "Original" : "Mods, Original") + ": the game's gauntlet. Computer: the arrow of your system.";
        r.push_back(g);
        r.push_back(pointerSizeRow());
    }
    r.push_back(texRow("Map cursor", "cursor", "The cursor on the tiles of the map."));
    if (findMod(kSharpFont)) {
        r.push_back(srcRow("Fonts", fontSrc(), madeFonts() || havePackFonts(), [](int v) {
            if (v != SRC_ORIGINAL) sharpFontOn(true);
            fe10_setting_set("textures.fonts", srcName(v));
            fe10_setting_set("textures.font_files", v == SRC_ORIGINAL ? "game" : "made");
        }, "The game's letters, redrawn sharp (restart needed)."));
        restartLine(r.back(), restartPending("fonts"));
        r.push_back(srcRow("Text graphics", labelSrc(), havePack() || !strcmp(fe10_setting("textures.labels", "hd"), "mods"), [](int v) {
            if (v != SRC_ORIGINAL) sharpFontOn(false);
            fe10_setting_set("textures.labels", srcName(v));
        }, "Words drawn as pictures: Time, Turn, HP, Hit, the status tabs."));
    } else {
        r.push_back(texRow("Fonts", "fonts", "The game's letters. Takes full effect after a restart."));
        r.push_back(texRow("Text graphics", "labels", "Words drawn as pictures: Time, Turn, HP, Hit, the status tabs."));
    }
    if (const Mod* bi = findMod(kButtonIcons)) {
        r.push_back(srcRow("Button icons", buttonSrc(), true, [](int v) {
            fe10_setting_set((std::string("mods.") + kButtonIcons).c_str(), v == SRC_ORIGINAL ? "off" : "on");
            fe10_setting_set("textures.buttons", v == SRC_MODS ? "mods" : "made");
        }, "Your own keys and buttons in the game's help bars."));
        GRow b = modChoice(*bi, "Button set", "Automatic: what you play with, the keyboard too.");
        b.names.erase(b.names.begin());   /* "Off": the row above */
        b.cur = std::max(0, b.cur - 1);
        b.set = [set = b.set](int v) { set(v + 1); };
        b.enabled = modOn(*bi);
        b.indent = 1;
        r.push_back(b);
    } else {
        r.push_back(grow_info("Button icons: Original (not made yet: Textures > Generate HD Pack)."));
    }
    r.push_back(texRow("Items and weapons", "icons", "The icons of items, weapons, skills and affinities."));
    r.push_back(texRow("Portraits", "portraits", "The faces in conversations and menus."));
    r.push_back(texRow("Illustrations", "illustrations", "The large pictures of the story and the endings."));
    r.push_back(texRow("Characters and effects", "characters", "The 3D models of the units and their weapons, and the effects."));
}

void fe10_rows_units(GRows& r) {
    const bool have = findMod(kBattleModels) != nullptr, on = unitModels();
    if (!on) r.push_back(grow_info(have ? "Units on the map is set to Original (Customize)." : "The battle models are not made yet."));
    auto add = [&](GRow g) {
        g.enabled = on;
        r.push_back(g);
    };
    add(grow_choice_more("Size", "map.battle_models_scale", {"1.4", "1.6", "1.8", "2.0", "2.2"}, {"1.4", "1.6", "1.8", "2.0", "2.2"},
                         "How large the units stand on the map (restart needed).", "1.8", {}));
    restartLine(r.back(), unitPending("scale"));
    add(grow_toggle("Weapons", "map.battle_models_show_weapons", "The units hold the weapon they have equipped (restart needed).", 1));
    restartLine(r.back(), unitPending("weapons"));
    add(grow_toggle("Dark outline", "map.battle_models_outline",
                    "The original game's dark edge around the units. It does not suit the finer battle models.", 0));
    add(grow_choice("Map motions", "map.battle_models_motions", {"battle", "map"}, {"Off", "On"},
                    "On: the units move as on the original map. Off: only with the motions of the battle scenes (restart needed).", "map"));
    restartLine(r.back(), unitPending("motions"));
    fe10_rows_bmgen(r, have);
}

/* below the (last) mod with replacement movies, so that everything about the movies is in one place */
static void rowsMovies(GRows& r, bool on) {
    /* the Blu-ray has only Japanese sound, the supported disc (US) only English; other videos: unknown */
    const bool bluray = fe10_modbuild_movies() > 0;
    GRow sound = grow_choice("Movie language", "textures.movie_sound", {"video", "game"},
                             {bluray ? "Japanese" : "Video", "English"},
                             bluray ? "Japanese: the sound of the Blu-ray. English: the sound of the original game."
                                    : "Video: the sound of the replacement movie. English: the sound of the original "
                                      "game, also for a video without sound.", "video");
    if (!on) sound.cur = 1;   /* the original movies play */
    sound.enabled = on;
    sound.indent = 1;
    r.push_back(sound);
    r.push_back(grow_choice("Subtitles", "textures.movie_subtitles", {"off", "on"}, {"Off", "On"},
                            "The game's English subtitles for the story movies.", "on"));
    r.back().indent = 1;
}
/* the movies from the player's Blu-ray (modbuild.cpp); not there once all of them are */
static void rowBluray(GRows& r) {
    const int st = fe10_modbuild_state();
    const bool busy = st == FE10_BUILD_RUNNING || st == FE10_BUILD_MOVIES;
    if (!busy && fe10_modbuild_movies() == 10) return;
    r.push_back(grow_action(busy ? "Import HD Movies (working)" : "Import HD Movies from Blu-ray", [] {
        fe10_modbuild_show(FE10_WIN_MOVIES);
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, busy ? "Shows how far it is. Each movie is used as soon as it is done."
            : "Converts the movies of your own Blu-ray \"Fire Emblem HD Movie Collection\" for the game."));
}

void fe10_rows_mods(GRows& r) {
    const bool hd = strcmp(fe10_setting("textures.movies", "hd"), "original") != 0;   /* F2 */
    const Mod* lastMovies = nullptr;
    bool moviesOn = false;
    /* the converter's folder is there before its first movie */
    auto noMovies = [](const Mod& m) { return m.hasVideos && m.id == "hd-movies" && !fe10_modbuild_movies(); };
    for (const Mod& m : gMods)
        if (m.hasVideos && !noMovies(m)) {
            lastMovies = &m;
            moviesOn |= hd && modOn(m);
        }
    for (Mod& m : gMods) {
        if (!m.hasVideos && (m.id == kButtonIcons || m.id == kSharpFont)) continue;   /* page "Customize Textures" */
        if (m.id == kBattleModels || m.id == kProps) continue;   /* the same: "Units on the map" */
        if (noMovies(m)) continue;
        GRow row;
        row.kind = GRow::Toggle;
        row.label = modLabel(m);
        row.names = {"Off", "On"};
        row.cur = modOn(m) && (hd || !m.hasVideos) ? 1 : 0;
        std::string id = m.id;
        const bool videos = m.hasVideos;
        row.set = [id, videos](int v) {
            fe10_setting_set(("mods." + id).c_str(), v ? "on" : "off");
            if (videos) {
                if (v) {   /* switched on: with their own sound */
                    fe10_setting_set("textures.movies", "hd");
                    fe10_setting_set("textures.movie_sound", "video");
                }
                fe10_hdmovie_switch(id.c_str(), v);
            }
            fe10_settings_save();
            gDirty = true;
        };
        row.help = m.id == kHdFolder ? "The HD textures in the folder chosen under Textures > Mod folder."
                   : !m.description.empty() ? m.description
                   : m.hasVideos ? "Movies from the mod folder \"" + m.id + "\" in place of the original ones."
                   : isTexPack(m) ? "HD texture pack in the mods folder (\"" + m.id + "\")."
                                 : "Mod folder \"" + m.id + "\".";
        /* another variant of a mod that runs: the line stands below that row */
        const bool pending = restartPending("mod " + id), other = pending && unitPending(("mod " + id).c_str());
        restartLine(row, pending && !other);
        r.push_back(row);
        if (!m.variants.empty()) {
            GRow v;
            v.kind = GRow::Choice;
            v.label = "Variant";
            v.indent = 1;
            std::string cur = wantVariant(m);
            for (size_t i = 0; i < m.variants.size(); i++) {
                v.names.push_back(i < m.labels.size() && !m.labels[i].empty() ? m.labels[i] : m.variants[i]);
                if (m.variants[i] == cur) v.cur = (int)i;
            }
            std::vector<std::string> vals = m.variants;
            v.set = [id, vals](int i) {
                fe10_setting_set(("mods." + id + ".variant").c_str(), vals[i].c_str());
                fe10_settings_save();
                gDirty = true;
            };
            v.enabled = row.cur != 0;
            v.help = m.hasFiles ? "Replaced game files (fonts, models) switch after a restart." : "Switches right away.";
            restartLine(v, other);
            r.push_back(v);
        }
        if (&m == lastMovies) {
            rowsMovies(r, moviesOn);
            rowBluray(r);
        }
    }
    if (!lastMovies) rowBluray(r);
    if (r.empty()) r.push_back(grow_info("No mods yet. Put them into the mod folder, then Rescan."));
    r.push_back(grow_action("Show Mod Folder", [] {
        fe10_texpack_open_mods_dir();
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, "Opens the mods folder: drop mods here (or a texture pack folder), then Rescan."));
    r.push_back(grow_action("Rescan Mod Folder", [] {
        rescanMods();
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, "Looks for new or removed mods in the mods folder."));
}

void fe10_rows_tempo(GRows& r) {
    r.push_back(grow_choice("Battle scenes", "speed.battle", {"1", "1.5", "2", "3"}, {"1x", "1.5x", "2x", "3x"},
                            "Speed while a full battle scene plays (battle dialogue stays normal)."));
    r.push_back(grow_choice("Enemy phase", "speed.enemy", {"1", "2", "3", "5"}, {"1x", "2x", "3x", "5x"},
                            "Speed of the enemy and allied phases, their battles included."));
    r.push_back(grow_choice("Exp and Level up animation", "speed.windows", {"1", "1.5", "2", "2.5", "3"},
                            {"1x", "1.5x", "2x", "2.5x", "3x"}, "Speed of the EXP bar and the level-up window."));
}

void fe10_rows_interface(GRows& r) {
    r.push_back(grow_head("Text"));
    auto add = [&](GRow g) {
        g.indent = 1;
        r.push_back(g);
    };
    add(grow_toggle("Instant text", "text.instant", "Whole pages appear at once, without pauses (like Text Speed Max)."));
    add(grow_choice("Auto-advance", "text.auto", {"off", "slow", "normal", "fast"}, {"Off", "Slow", "Normal", "Fast"},
                    "Pages turn by themselves after a reading pause; long pages wait longer."));
    add(grow_choice("Help window", "ui.help_size", {"60", "70", "85", "100"}, {"Small", "Medium", "Large", "Original"},
                    "The size of the window that explains an entry, a value or an item.", "100"));
    r.push_back(grow_head("Buttons and commands"));
    add(grow_choice("Button hints", "input.hints", {"all", "game", "off"}, {"All", "Game's own", "Off"},
                    "The line with the buttons at the bottom. All: also turbo, rewind, danger zone and this menu. Off: no line.", "all"));
    GRows b;
    fe10_rows_interface_buttons(b);
    for (GRow& g : b) add(g);
    add(grow_choice("Weapon in forecast", "battle.forecast_weapons", {"direct", "off", "menu"}, {"Instead of menu", "Off", "After menu"},
                    "Change the weapon in the battle forecast with " + fe10_input_name(fe10_forecast_action(1)) + " (next) and " +
                        fe10_input_name(fe10_forecast_action(0)) + " (previous). Instead of menu: without the weapon menu before it.", "direct"));
    r.push_back(grow_head("Units and battles"));
    add(grow_choice("Danger zone colour", "map.danger_color", {"yellow", "green", "pink", "white", "original"},
                    {"Yellow", "Green", "Pink", "White", "Game colour"},
                    "Where enemies can attack next turn, switched on the map with " + dangerButton() +
                        ". Single marked enemies stay orange."));
    GRows info;
    fe10_rows_info(info);
    for (GRow& g : info) add(g);
    add(grow_toggle("Hidden items", "map.hidden_items",
                    "Marks tiles with buried treasure with a soft golden glow. Spoiler: shows every hidden item.", 1));
    add(grow_toggle("Portraits in menus", "ui.prep_portraits",
                    "Base Items and Skills screens: the unit panel shows the unit's portrait instead of "
                    "the small turning map model.", 1));
}

void fe10_rows_rules(GRows& r) {
    r.push_back(grow_choice("Level-ups", "rules.levelups", {"original", "fixed", "max"}, {"Random", "Average", "Maximum"},
                            "Average: no luck, stats rise as often as their growth rates say. "
                            "Maximum: every stat with a growth rate rises. Stat caps still apply."));
    const bool all = fe10_extras_unlocked();
    r.push_back(grow_toggle("Unlock everything", "extras.unlock",
                            "Without clearing the game first: Hard mode, the Sound Room with every track, movies and replay "
                            "events. Your save files are not changed."));
    GRow hard = grow_toggle("Unlock Hard mode", "rules.unlock_hard",
                            "Only Hard for a new game. In the original it is locked until the game was cleared on Normal.", 1);
    if (all) hard.cur = 1, hard.enabled = false;
    hard.indent = 1;
    r.push_back(hard);
    r.push_back(grow_toggle("Always find treasure", "map.treasure_sure",
                            "A unit that waits on buried treasure always finds it (normally a random roll).", 1));
    fe10_rows_testmap_enter(r);
}
