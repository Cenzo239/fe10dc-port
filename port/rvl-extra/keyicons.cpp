/* keyicons.cpp: the button-icons mod's Keyboard set (mod menu > Textures > Button icons).
 *
 * The mod brings a kit (tools/mods/button_icons: draw_keys.py, build_button_icons.py):
 *   Keyboard/keys/ + keys.tsv         a picture of every key and mouse button, by the name input.cpp uses
 *   Keyboard/icon.png, icon_wide.png  the game's icon sheets (4:3, 16:9) at 4x without their button glyphs
 *   Keyboard/cells.tsv                the sheets' texture keys, and which button goes into which cell
 * This file puts the pictures of the inputs that are bound now into the sheets and hands them to
 * Aurora as the textures' replacement: every help text of the game then names the player's own keys.
 * Mouse buttons are shown for Confirm and Back while the mouse is in use, keys otherwise.
 * The controllers' sets are finished sheets of the default controls. Where the player has bound another
 * button, its picture is put over that cell the same way (padContent). */
#include "fe10/gamemenu.h"
#include "fe10/input.h"
#include "fe10/keyicons.h"

#include <dolphin/gx.h>
#include <aurora/texture.hpp>
#include <SDL3/SDL_surface.h>
#include <imgui.h>
#include <aurora/imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
struct Img { int w = 0, h = 0; std::vector<uint8_t> px; };   /* RGBA */
using ImgPtr = std::shared_ptr<const Img>;
constexpr uint32_t kRgba8 = 0x46;   /* GX_TF_RGBA8_PC */

ImgPtr png(const fs::path& p) {
    SDL_Surface* s = fe10_load_png(p.string().c_str());
    if (!s) return nullptr;
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) return nullptr;
    auto im = std::make_shared<Img>();
    im->w = c->w, im->h = c->h, im->px.resize((size_t)c->w * c->h * 4);
    for (int y = 0; y < c->h; y++) memcpy(&im->px[(size_t)y * c->w * 4], (uint8_t*)c->pixels + y * c->pitch, (size_t)c->w * 4);
    SDL_DestroySurface(c);
    return im;
}

/* w x h: every pixel is the mean of the area it covers */
Img scaled(const Img& in, int w, int h) {
    struct Span { int from; std::vector<float> f; };
    auto spans = [](int n, int m) {
        std::vector<Span> v(m);
        for (int i = 0; i < m; i++) {
            float a = (float)i * n / m, b = (float)(i + 1) * n / m;
            if (b - a < 1) { const float c = (a + b) / 2; a = std::max(0.f, c - 0.5f), b = std::min((float)n, c + 0.5f); }
            v[i].from = (int)a;
            for (int k = (int)a; k < n && k < b; k++) v[i].f.push_back(std::min(b, k + 1.f) - std::max(a, (float)k));
        }
        return v;
    };
    Img out;
    out.w = w, out.h = h, out.px.resize((size_t)w * h * 4);
    const std::vector<Span> sx = spans(in.w, w), sy = spans(in.h, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float s[4] = {}, all = 0;
            for (size_t j = 0; j < sy[y].f.size(); j++)
                for (size_t i = 0; i < sx[x].f.size(); i++) {
                    const uint8_t* p = &in.px[((size_t)(sy[y].from + j) * in.w + sx[x].from + i) * 4];
                    const float f = sy[y].f[j] * sx[x].f[i], a = f * p[3];
                    s[0] += p[0] * a, s[1] += p[1] * a, s[2] += p[2] * a, s[3] += a, all += f;
                }
            uint8_t* d = &out.px[((size_t)y * w + x) * 4];
            for (int k = 0; k < 3; k++) d[k] = s[3] > 0 ? (uint8_t)(s[k] / s[3] + 0.5f) : 0;
            d[3] = all > 0 ? (uint8_t)(s[3] / all + 0.5f) : 0;
        }
    return out;
}

/* ---- the kit ---- */
struct Cell { int x, y, w, h, full; std::string role; };   /* full: the width before the squeeze for 16:9 */
struct Sheet { std::string file, key; std::vector<Cell> cells; ImgPtr im; };
struct Kit {
    std::string style;                                              /* a controller's set; empty: the keys */
    fs::path dir;                                                   /* empty: not built */
    std::map<std::string, std::pair<std::string, std::string>> keys;   /* input -> its picture, its wide picture */
    std::map<std::string, ImgPtr> pictures;                         /* by file */
    std::vector<Sheet> sheets;
};
Kit gKit;

std::vector<std::string> split(const std::string& l) {
    std::vector<std::string> v(1);
    for (char c : l)
        if (c == '\t') v.emplace_back();
        else if (c != '\r') v.back() += c;
    return v;
}
void loadKit(const std::string& folder, const std::string& style) {
    if (gKit.dir == folder && gKit.style == style) return;
    gKit = {};
    gKit.dir = folder, gKit.style = style;
    std::ifstream keys(gKit.dir / "keys" / "keys.tsv"), cells(gKit.dir / "cells.tsv");
    for (std::string l; std::getline(keys, l);)
        if (auto v = split(l); v.size() >= 2 && l.compare(0, 2, "# ") != 0) gKit.keys[v[0]] = {v[1], v.size() > 2 ? v[2] : ""};
    for (std::string l; std::getline(cells, l);) {
        auto v = split(l);
        if (l.empty() || l[0] == '#') continue;
        if (v.size() == 2) gKit.sheets.push_back({v[0], v[1], {}, nullptr});
        else if (v.size() == 6 && !gKit.sheets.empty())
            gKit.sheets.back().cells.push_back({atoi(v[0].c_str()), atoi(v[1].c_str()), atoi(v[2].c_str()), atoi(v[3].c_str()),
                                                atoi(v[4].c_str()), v[5]});
    }
}
ImgPtr picture(const fs::path& file) {
    auto [it, fresh] = gKit.pictures.try_emplace(file.string());
    if (fresh) it->second = png(file);
    return it->second;
}
ImgPtr padButton(const std::string& role);
ImgPtr keyPicture(const std::string& input, bool wide) {
    if (!gKit.style.empty()) return padButton(input);
    auto it = gKit.keys.find(input);
    if (it == gKit.keys.end()) it = gKit.keys.find("Mouse " + input);   /* "Wheel Up" */
    if (it == gKit.keys.end()) return nullptr;
    const auto& [file, big] = it->second;
    return picture(gKit.dir / "keys" / (wide && !big.empty() ? big : file));
}

/* ---- the icon sheets ---- */
/* what stands in a cell: inputs, and how they are arranged */
struct Content {
    enum { One, Column, Row, Cross, Keep } how = One;   /* Keep: what the sheet has there */
    std::vector<std::string> in;
};
/* which control the game means by a button of the Wii Remote (row 3) or of the GameCube controller (row 1) */
const std::map<std::string, int> kAct = {
    {"south", FE10_ACT_CONFIRM}, {"east", FE10_ACT_CANCEL}, {"west", FE10_ACT_WII_A}, {"north", FE10_ACT_WII_B},
    {"start", FE10_ACT_PLUS}, {"back", FE10_ACT_MINUS}, {"lt", FE10_ACT_STATUS}, {"guide", FE10_ACT_MENU}};
const std::map<std::string, int> kCube = {   /* X, Y, Z, L */
    {"south", FE10_ACT_CONFIRM}, {"east", FE10_ACT_CANCEL}, {"west", FE10_ACT_NEXT_UNIT}, {"north", FE10_ACT_STATUS}, {"rb", FE10_ACT_WII_A},
    {"start", FE10_ACT_PLUS}, {"back", FE10_ACT_MENU}, {"lt", FE10_ACT_CAM_MODE}, {"rt", FE10_ACT_MINUS}, {"guide", FE10_ACT_MENU}};
/* the game sees a sideways Wii Remote (row 3 of the sheet); mapping.tsv names its buttons by the
   controller's: south = Wii 2 = Confirm, east = Wii 1 = Back ... */
Content content(const std::string& role, int row) {
    if (row == 2) {   /* no game line shows it: the port's own buttons in the help bars (fe10_keyicons_code) */
        static const std::map<std::string, int> kPort = {
            {"lb", FE10_ACT_WII_B}, {"rt", FE10_ACT_TURBO}, {"back", FE10_ACT_MENU}, {"rs_press", FE10_ACT_REWIND}};
        if (auto it = kPort.find(role); it != kPort.end()) return {Content::One, {fe10_input_prompt(it->second)}};
        if (role == "rs_h") return {Content::Row, {fe10_input_prompt(FE10_ACT_CAM_LEFT), fe10_input_prompt(FE10_ACT_CAM_RIGHT)}};
    }
    const auto& act = fe10_input_cube() ? kCube : kAct;
    if (auto it = act.find(role); it != act.end()) return {Content::One, {fe10_input_prompt(it->second)}};
    const std::string u = fe10_input_prompt(FE10_ACT_UP), d = fe10_input_prompt(FE10_ACT_DOWN), l = fe10_input_prompt(FE10_ACT_LEFT),
                      r = fe10_input_prompt(FE10_ACT_RIGHT);
    using V = std::vector<std::string>;
    /* arrow keys that stand together have a picture of their own */
    if (role == "dpad_v" || role == "ls_v") return V{u, d} == V{"Up", "Down"} ? Content{Content::One, {"Up+Down"}} : Content{Content::Column, {u, d}};
    if (role == "dpad_h" || role == "ls_h") return V{l, r} == V{"Left", "Right"} ? Content{Content::One, {"Left+Right"}} : Content{Content::Row, {l, r}};
    if (role.compare(0, 4, "dpad") == 0 || role.compare(0, 2, "ls") == 0)
        return V{u, l, d, r} == V{"Up", "Left", "Down", "Right"} ? Content{Content::One, {"Arrows"}} : Content{Content::Cross, {u, l, d, r}};
    if (fe10_input_cube() && role.compare(0, 2, "rs") == 0) {   /* the C stick: the camera's keys */
        const std::string cl = fe10_input_prompt(FE10_ACT_CAM_LEFT), cr = fe10_input_prompt(FE10_ACT_CAM_RIGHT);
        if (role == "rs_v") return {Content::Column, {fe10_input_prompt(FE10_ACT_CAM_UP), fe10_input_prompt(FE10_ACT_CAM_DOWN)}};
        return {Content::Row, {cl, cr}};
    }
    return {};   /* no key does this: the cell stays empty (the game never shows it) */
}
/* a controller's sheet: the cells of buttons whose control lies on another button now. Row 2 stays, the port's
   own hints take their buttons from it (fe10_keyicons_code) */
Content padContent(const std::string& role, int row) {
    const bool cube = fe10_input_cube();
    const auto& act = cube ? kCube : kAct;
    const auto it = act.find(role);
    /* R (Minus) has no button by default and the game never names it; the Nunchuk (lt) is never there */
    if (row != (cube ? 1 : 3) || it == act.end() || (cube ? it->second == FE10_ACT_MINUS : role == "lt")) return {Content::Keep, {}};
    std::vector<std::string> in = fe10_input_pad_roles(it->second, role);
    if (in.size() == 1 && in[0] == role) return {Content::Keep, {}};
    if (in.size() > 2) in.resize(2);
    return {in.size() == 2 ? Content::Row : Content::One, in};
}
void paste(Img& to, const Img& im, int x0, int y0) {
    for (int y = 0; y < im.h; y++)
        for (int x = 0; x < im.w; x++) {
            const uint8_t* s = &im.px[((size_t)y * im.w + x) * 4];
            const int X = x0 + x, Y = y0 + y;
            if (s[3] && X >= 0 && Y >= 0 && X < to.w && Y < to.h) memcpy(&to.px[((size_t)Y * to.w + X) * 4], s, 4);
        }
}
/* the picture of `input` as large as it fits into w x h, centred there, or at its right end: a small key in a
   shoulder button's wide cell stands next to its label then */
void put(Img& to, const std::string& input, float x, float y, float w, float h, bool right = false) {
    ImgPtr p = keyPicture(input, w > h * 1.4f);
    if (!p) return;
    const float k = std::min(w / p->w, h / p->h);
    const int pw = std::max(1, (int)(p->w * k + 0.5f)), ph = std::max(1, (int)(p->h * k + 0.5f));
    paste(to, scaled(*p, pw, ph), (int)(x + (right ? w - pw : (w - pw) / 2) + 0.5f), (int)(y + (h - ph) / 2 + 0.5f));
}
std::shared_ptr<Img> compose(Sheet& sh, const std::vector<Content>& all) {
    if (!sh.im) sh.im = png(gKit.style.empty() ? gKit.dir / sh.file
                                               : gKit.dir.parent_path() / gKit.style / "textures" / "other" / (sh.key + ".png"));
    if (!sh.im) return nullptr;
    auto im = std::make_shared<Img>(*sh.im);
    const int k = gKit.style.empty() ? 96 : im->h / 12;   /* cells.tsv is for 4x, a controller's sheet can be larger */
    for (size_t i = 0; i < all.size(); i++) {
        Cell c = sh.cells[i];
        for (int* v : {&c.x, &c.y, &c.w, &c.h, &c.full}) *v = *v * k / 96;
        const std::vector<std::string>& in = all[i].in;
        if (all[i].how == Content::Keep) continue;
        if (!gKit.style.empty())   /* the default's button goes */
            for (int y = std::max(c.y, 0); y < std::min(c.y + c.h, im->h); y++)
                for (int x = std::max(c.x, 0); x < std::min(c.x + c.w, im->w); x++) memset(&im->px[((size_t)y * im->w + x) * 4], 0, 4);
        if (in.empty()) continue;
        Img cell;
        cell.w = c.full, cell.h = c.h, cell.px.resize((size_t)c.full * c.h * 4);
        const float m = c.h * 0.03f, w = c.full - 2 * m, h = c.h - 2 * m, s = w / 3;
        switch (all[i].how) {
        case Content::One: put(cell, in[0], m, m, w, h, w > h * 1.4f); break;
        case Content::Column: put(cell, in[0], m, m, w, h / 2 - 1), put(cell, in[1], m, m + h / 2 + 1, w, h / 2 - 1); break;
        case Content::Row: put(cell, in[0], m, m, w / 2 - 1, h), put(cell, in[1], m + w / 2 + 1, m, w / 2 - 1, h); break;
        case Content::Cross:
            put(cell, in[0], m + s, m + h / 2 - s, s, s);
            for (int k = 1; k < 4; k++) put(cell, in[k], m + (k - 1) * s, m + h / 2, s, s);
            break;
        case Content::Keep: break;
        }
        paste(*im, c.full == c.w ? cell : scaled(cell, c.w, c.h), c.x, c.y);
    }
    return im;
}

using Bytes = std::shared_ptr<const std::vector<uint8_t>>;
struct Pic { int w, h; Bytes levels; };
struct Made { std::string sig; std::vector<Pic> pics; };
std::vector<Made> gMade;    /* the last few: mouse and keys take turns */
std::vector<Pic> gShown;    /* Aurora reads them when the sheets are drawn */
std::vector<aurora::texture::ReplacementRegistration> gReg;

void hide() {
    for (auto& r : gReg) aurora::texture::unregister_replacement(r);
    gReg.clear(), gShown.clear();
}

/* ---- single pictures for the port's own menus ---- */
struct Source {
    std::string mod, style;
    std::map<std::string, fs::path> keys;     /* input -> its picture, the wide one where there is one */
    std::map<std::string, Cell> cells;        /* role -> its cell in the sheet of 24 x 24 cells */
    std::string narrow;                       /* " lb rb ": these have one cell in row 2, not two */
    ImgPtr sheet;                             /* the style's finished sheet */
    std::map<std::string, ImgPtr> art;        /* what was asked for; null: there is none */
};
Source gSource;
struct Up { ImTextureID id; float aspect; };
std::map<std::string, Up> gUp;   /* by mod, style, name and height; kept, Aurora has no way to give one back */

/* the cells of the sheets (mapping.tsv, a copy lies in the mod), and the texture key of icon.png */
void loadSource() {
    const fs::path mod(gSource.mod);
    std::ifstream keys(mod / "Keyboard" / "keys" / "keys.tsv"), sheets(mod / "Keyboard" / "cells.tsv"), map(mod / "mapping.tsv");
    for (std::string l; std::getline(keys, l);)
        if (auto v = split(l); v.size() >= 2 && l.compare(0, 2, "# ") != 0)
            gSource.keys[v[0]] = mod / "Keyboard" / "keys" / (v.size() > 2 && !v[2].empty() ? v[2] : v[1]);
    std::string key;
    for (std::string l; key.empty() && std::getline(sheets, l);)
        if (auto v = split(l); v.size() == 2 && v[0] == "icon.png") key = v[1];
    if (!key.empty()) gSource.sheet = png(mod / gSource.style / "textures" / "other" / (key + ".png"));
    const int k = gSource.sheet ? gSource.sheet->h / 12 : 96;   /* 4x or 6x */
    for (std::string l; std::getline(map, l);)
        if (auto v = split(l); v.size() >= 5 && v[0] == "icon" && !v[4].empty())
        {
            const Cell c{atoi(v[2].c_str()) * k, atoi(v[1].c_str()) * k, atoi(v[3].c_str()) * k, k, 0, v[4]};
            Cell& have = gSource.cells.try_emplace(v[4], c).first->second;
            if (c.w > have.w) have = c;   /* a shoulder button has a wide cell too */
            if (v[1] == "2" && v[3] == "1") gSource.narrow += " " + v[4] + " ";
        }
}
/* the cell without the empty columns at its sides */
ImgPtr cut(const Img& sheet, const Cell& c) {
    if (c.x < 0 || c.y < 0 || c.x + c.w > sheet.w || c.y + c.h > sheet.h) return nullptr;
    int a = c.w, b = -1;
    for (int y = 0; y < c.h; y++)
        for (int x = 0; x < c.w; x++)
            if (sheet.px[((size_t)(c.y + y) * sheet.w + c.x + x) * 4 + 3] > 8) a = std::min(a, x), b = std::max(b, x);
    if (b < a) return nullptr;
    auto im = std::make_shared<Img>();
    im->w = b - a + 1, im->h = c.h, im->px.resize((size_t)im->w * im->h * 4);
    for (int y = 0; y < c.h; y++) memcpy(&im->px[(size_t)y * im->w * 4], &sheet.px[((size_t)(c.y + y) * sheet.w + c.x + a) * 4], (size_t)im->w * 4);
    return im;
}
/* n rows less at the top and at the bottom, where they are empty */
ImgPtr trimRows(const ImgPtr& im, int n) {
    for (int y = 0; y < n; y++)
        for (int x = 0; x < im->w; x++)
            if (im->px[((size_t)y * im->w + x) * 4 + 3] > 8 || im->px[((size_t)(im->h - 1 - y) * im->w + x) * 4 + 3] > 8) return im;
    auto out = std::make_shared<Img>();
    out->w = im->w, out->h = im->h - 2 * n;
    out->px.assign(im->px.begin() + (long)((size_t)n * im->w * 4), im->px.begin() + (long)((size_t)(im->h - n) * im->w * 4));
    return out;
}
ImgPtr padButton(const std::string& role) {
    auto [it, fresh] = gKit.pictures.try_emplace("pad/" + role);
    if (fresh)
        if (auto c = gSource.cells.find(role); gSource.sheet && c != gSource.cells.end()) it->second = cut(*gSource.sheet, c->second);
    return it->second;
}
}  // namespace

static bool gSheets;   /* false: the game has the button pictures of a pack, its cells are not known */
void fe10_keyicons_source(const std::string& mod, const std::string& style, bool sheets) {
    gSheets = sheets;
    if (mod == gSource.mod && style == gSource.style) return;
    gSource = {};
    gSource.mod = mod, gSource.style = style;
    if (!mod.empty()) loadSource();
}

bool fe10_keyicons_picture(const std::string& name, float h, unsigned long long* id, float* aspect) {
    if (gSource.mod.empty() || name.empty()) return false;
    auto [it, fresh] = gSource.art.try_emplace(name);
    if (fresh) {
        if (name.compare(0, 4, "pad/") == 0) {
            auto c = gSource.cells.find(name.substr(4));
            if (gSource.sheet && c != gSource.cells.end()) {
                it->second = cut(*gSource.sheet, c->second);
                /* LB has no wide cell as RB, LT and RT (1.25 cells there): without the empty rows it is as large */
                if (it->second && c->second.w == c->second.h && c->first == "lb")
                    it->second = trimRows(it->second, c->second.h / 10);
            }
        } else {
            auto f = gSource.keys.find(name);
            if (f == gSource.keys.end()) f = gSource.keys.find("Mouse " + name);   /* "Wheel Up" */
            if (f != gSource.keys.end()) it->second = png(f->second);
        }
    }
    const ImgPtr im = it->second;
    if (!im || im->w <= 0 || im->h <= 0) return false;
    /* a few sizes only: a window that is resized asks for every height */
    const int size = std::clamp(((int)std::ceil(h) + 7) / 8 * 8, 16, std::max(16, im->h));
    auto [up, made] = gUp.try_emplace(gSource.mod + "|" + gSource.style + "|" + name + "|" + std::to_string(size), Up{0, 1.f});
    if (made) {
        const Img s = scaled(*im, std::max(1, (int)((float)im->w * size / im->h + 0.5f)), size);
        up->second = {(ImTextureID)aurora_imgui_add_texture((uint32_t)s.w, (uint32_t)s.h, s.px.data()), (float)im->w / im->h};
    }
    if (!up->second.id) return false;
    *id = (unsigned long long)up->second.id, *aspect = up->second.aspect;
    return true;
}

/* the help text code (cells of window/icon.cms, row 2; a wide one of an older mod is two) of a button the port has for itself;
   picture: "pad/<role>" for a controller. "" without a cell for it */
std::string fe10_keyicons_code(int action, const std::string& picture) {
    static const std::map<std::string, std::string> kCode = {
        {"south", "#P040"}, {"east", "#P041"}, {"west", "#P042"}, {"north", "#P043"}, {"lb", "#P044#P045"}, {"rb", "#P046#P047"},
        {"lt", "#P048"}, {"rt", "#P049"}, {"start", "#P04A"}, {"dpad", "#P04B"}, {"rs_v", "#P051"}, {"rs_h", "#P052"},
        {"back", "#P053"}, {"guide", "#P054"}, {"rs_press", "#P055"}};
    if (fe10_keyicons_shown()) {   /* its key stands there (content) */
        const char* role = action == FE10_ACT_WII_B ? "lb" : action == FE10_ACT_TURBO ? "rt" : action == FE10_ACT_MENU ? "back"
                         : action == FE10_ACT_REWIND ? "rs_press" : action == FE10_ACT_CAM_LEFT ? "rs_h"
                         : action == FE10_ACT_CAM_MODE && fe10_input_cube() ? "lt" : action == FE10_ACT_WII_A && fe10_input_cube() ? "rb" : nullptr;
        if (!role || fe10_input_prompt(action).empty()) return "";
        for (const Sheet& sh : gKit.sheets)
            for (const Cell& c : sh.cells)
                if (c.role == role && c.y / c.h == 2) return c.full > c.h ? kCode.at(role) : kCode.at(role).substr(0, 5);
        return "";
    }
    if (picture.compare(0, 4, "pad/") != 0 || !gSource.sheet || !gSheets) return "";
    const std::string role = picture.substr(4);
    const auto it = kCode.find(role);
    if (it == kCode.end() || !gSource.cells.count(role)) return "";
    return gSource.narrow.find(" " + role + " ") != std::string::npos ? it->second.substr(0, 5) : it->second;
}

/* L and Z of the GameCube controller have two cells in the game's texts; for a help bar one is enough, with two there
   is a gap around the button. A picture without a cell of its own stands at the right end of the two (put) */
void fe10_keyicons_short(std::string& text) {
    if (!fe10_input_cube()) return;
    static const struct { const char *wide, *right; int action; const char* role; } kWide[] = {
        {"#P024#P025", "#P025", FE10_ACT_CAM_MODE, "lt"}, {"#P028#P029", "#P029", FE10_ACT_WII_A, "rb"}};
    const bool keys = fe10_keyicons_shown();
    if (!keys && (!gSource.sheet || !gSheets)) return;   /* the game's own pictures or a pack's: as wide as they are */
    for (auto& w : kWide) {
        size_t at = text.find(w.wide);
        if (at == std::string::npos) continue;
        std::string code;
        if (keys) code = fe10_keyicons_code(w.action, "");
        else {
            const std::vector<std::string> in = fe10_input_pad_roles(w.action, w.role);
            if (in.size() > 1) continue;   /* a pair needs both */
            if (!in.empty()) code = fe10_keyicons_code(w.action, "pad/" + in[0]);
        }
        if (code.empty()) code = w.right;
        for (; at != std::string::npos; at = text.find(w.wide, at + code.size())) text.replace(at, 10, code);
    }
}

bool fe10_keyicons_shown(void) { return !gShown.empty() && gKit.style.empty(); }

void fe10_keyicons_frame(const std::string& folder, const std::string& style) {
    static int frame;
    static bool wasMouse;
    static std::string sig, was, wasStyle;
    const bool mouse = fe10_input_mouse_last();
    if (folder == was && style == wasStyle && mouse == wasMouse && ++frame % 10) return;   /* a new binding: six times a second */
    if ((folder != was || style != wasStyle) && !folder.empty()) gMade.clear(), sig.clear();
    was = folder, wasStyle = style, wasMouse = mouse;
    if (folder.empty()) {
        if (!gShown.empty()) hide(), sig.clear();
        gKit = {};   /* a mod built anew is read again */
        return;
    }
    loadKit(folder, style);
    std::vector<std::vector<Content>> all;
    std::string now;
    bool other = style.empty();   /* a controller's sheet as it is needs no replacement */
    for (const Sheet& sh : gKit.sheets) {
        all.emplace_back();
        for (const Cell& c : sh.cells) {
            const int row = c.h ? c.y / c.h : 0;
            all.back().push_back(style.empty() ? content(c.role, row) : padContent(c.role, row));
            if (!style.empty() && all.back().back().how != Content::Keep) other = true, now += c.role + "=";
            for (const std::string& s : all.back().back().in) now += s + "\t";
        }
    }
    if (!other) {
        if (!gShown.empty()) hide();
        sig.clear();
        return;
    }
    if (now == sig || all.empty()) return;
    sig = now;
    auto it = std::find_if(gMade.begin(), gMade.end(), [&](const Made& m) { return m.sig == now; });
    if (it == gMade.end()) {
        Made made{now, {}};
        for (size_t i = 0; i < gKit.sheets.size(); i++) {
            auto im = compose(gKit.sheets[i], all[i]);
            if (!im) return hide();
            /* with a level of half size: the game draws the sheet with GX_NEAR, stairs in an enlarged one;
             * Aurora filters a replacement of a few levels (patch 0012) */
            auto levels = std::make_shared<std::vector<uint8_t>>(im->px);
            const Img half = scaled(*im, im->w / 2, im->h / 2);
            levels->insert(levels->end(), half.px.begin(), half.px.end());
            made.pics.push_back({im->w, im->h, levels});
        }
        if (!style.empty()) gMade.clear();   /* large, and bindings change seldom */
        if (gMade.size() >= 4) gMade.erase(gMade.begin());
        gMade.push_back(std::move(made));
        it = gMade.end() - 1;
    }
    const auto old = gReg;
    const auto oldPics = gShown;
    gReg.clear(), gShown = it->pics;
    for (size_t i = 0; i < gShown.size(); i++)
        if (auto key = aurora::texture::parse_replacement_filename(gKit.sheets[i].key + ".png"))
            gReg.push_back(aurora::texture::register_replacement(
                *key, {.bytes = *gShown[i].levels, .width = (uint32_t)gShown[i].w, .height = (uint32_t)gShown[i].h, .mipCount = 2,
                       .gxFormat = kRgba8, .label = "fe10 keys"},
                {.priority = 11}));   /* above the mod's own pictures (10) */
    for (auto& r : old) aurora::texture::unregister_replacement(r);
    if (getenv("FE10_TRACE_MENU")) {
        std::replace(now.begin(), now.end(), '\t', '|');
        fprintf(stderr, "fe10-keys: %zu sheets: %s\n", gReg.size(), now.c_str());
    }
}
