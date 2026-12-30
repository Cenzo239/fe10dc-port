/* keyicons.cpp: the button-icons mod's Keyboard set (mod menu > Textures > Button icons).
 *
 * The mod brings a kit (tools/mods/button_icons: draw_keys.py, build_button_icons.py):
 *   Keyboard/keys/ + keys.tsv         a picture of every key and mouse button, by the name input.cpp uses
 *   Keyboard/icon.png, icon_wide.png  the game's icon sheets (4:3, 16:9) at 4x without their button glyphs
 *   Keyboard/cells.tsv                the sheets' texture keys, and which button goes into which cell
 * This file puts the pictures of the inputs that are bound now into the sheets and hands them to
 * Aurora as the textures' replacement: every help text of the game then names the player's own keys.
 * Mouse buttons are shown for Confirm and Back while the mouse is in use, keys otherwise. */
#include "fe10/gamemenu.h"
#include "fe10/input.h"
#include "fe10/keyicons.h"

#include <dolphin/gx.h>
#include <aurora/texture.hpp>
#include <SDL3/SDL_surface.h>

#include <algorithm>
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
void loadKit(const std::string& folder) {
    if (gKit.dir == folder) return;
    gKit = {};
    gKit.dir = folder;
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
ImgPtr keyPicture(const std::string& input, bool wide) {
    auto it = gKit.keys.find(input);
    if (it == gKit.keys.end()) it = gKit.keys.find("Mouse " + input);   /* "Wheel Up" */
    if (it == gKit.keys.end()) return nullptr;
    const auto& [file, big] = it->second;
    return picture(gKit.dir / "keys" / (wide && !big.empty() ? big : file));
}

/* ---- the icon sheets ---- */
/* what stands in a cell: inputs, and how they are arranged */
struct Content {
    enum { One, Column, Row, Cross } how = One;
    std::vector<std::string> in;
};
/* the game sees a sideways Wii Remote (row 3 of the sheet); mapping.tsv names its buttons by the
   controller's: south = Wii 2 = Confirm, east = Wii 1 = Back ... */
Content content(const std::string& role) {
    static const std::map<std::string, int> kAct = {
        {"south", FE10_ACT_CONFIRM}, {"east", FE10_ACT_CANCEL}, {"west", FE10_ACT_WII_A}, {"north", FE10_ACT_WII_B},
        {"start", FE10_ACT_PLUS}, {"back", FE10_ACT_MINUS}, {"lt", FE10_ACT_STATUS}, {"guide", FE10_ACT_MENU}};
    if (auto it = kAct.find(role); it != kAct.end()) return {Content::One, {fe10_input_prompt(it->second)}};
    const std::string u = fe10_input_prompt(FE10_ACT_UP), d = fe10_input_prompt(FE10_ACT_DOWN), l = fe10_input_prompt(FE10_ACT_LEFT),
                      r = fe10_input_prompt(FE10_ACT_RIGHT);
    using V = std::vector<std::string>;
    /* arrow keys that stand together have a picture of their own */
    if (role == "dpad_v" || role == "ls_v") return V{u, d} == V{"Up", "Down"} ? Content{Content::One, {"Up+Down"}} : Content{Content::Column, {u, d}};
    if (role == "dpad_h" || role == "ls_h") return V{l, r} == V{"Left", "Right"} ? Content{Content::One, {"Left+Right"}} : Content{Content::Row, {l, r}};
    if (role.compare(0, 4, "dpad") == 0 || role.compare(0, 2, "ls") == 0)
        return V{u, l, d, r} == V{"Up", "Left", "Down", "Right"} ? Content{Content::One, {"Arrows"}} : Content{Content::Cross, {u, l, d, r}};
    return {};   /* no key does this: the cell stays empty (the game never shows it) */
}
void paste(Img& to, const Img& im, int x0, int y0) {
    for (int y = 0; y < im.h; y++)
        for (int x = 0; x < im.w; x++) {
            const uint8_t* s = &im.px[((size_t)y * im.w + x) * 4];
            const int X = x0 + x, Y = y0 + y;
            if (s[3] && X >= 0 && Y >= 0 && X < to.w && Y < to.h) memcpy(&to.px[((size_t)Y * to.w + X) * 4], s, 4);
        }
}
/* the picture of `input` as large as it fits into w x h, centred there */
void put(Img& to, const std::string& input, float x, float y, float w, float h) {
    ImgPtr p = keyPicture(input, w > h * 1.4f);
    if (!p) return;
    const float k = std::min(w / p->w, h / p->h);
    const int pw = std::max(1, (int)(p->w * k + 0.5f)), ph = std::max(1, (int)(p->h * k + 0.5f));
    paste(to, scaled(*p, pw, ph), (int)(x + (w - pw) / 2 + 0.5f), (int)(y + (h - ph) / 2 + 0.5f));
}
std::shared_ptr<Img> compose(Sheet& sh, const std::vector<Content>& all) {
    if (!sh.im) sh.im = png(gKit.dir / sh.file);
    if (!sh.im) return nullptr;
    auto im = std::make_shared<Img>(*sh.im);
    for (size_t i = 0; i < all.size(); i++) {
        const Cell& c = sh.cells[i];
        const std::vector<std::string>& in = all[i].in;
        if (in.empty()) continue;
        Img cell;
        cell.w = c.full, cell.h = c.h, cell.px.resize((size_t)c.full * c.h * 4);
        const float m = c.h * 0.03f, w = c.full - 2 * m, h = c.h - 2 * m, s = w / 3;
        switch (all[i].how) {
        case Content::One: put(cell, in[0], m, m, w, h); break;
        case Content::Column: put(cell, in[0], m, m, w, h / 2 - 1), put(cell, in[1], m, m + h / 2 + 1, w, h / 2 - 1); break;
        case Content::Row: put(cell, in[0], m, m, w / 2 - 1, h), put(cell, in[1], m + w / 2 + 1, m, w / 2 - 1, h); break;
        case Content::Cross:
            put(cell, in[0], m + s, m + h / 2 - s, s, s);
            for (int k = 1; k < 4; k++) put(cell, in[k], m + (k - 1) * s, m + h / 2, s, s);
            break;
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
}  // namespace

bool fe10_keyicons_shown(void) { return !gShown.empty(); }

void fe10_keyicons_frame(const std::string& folder) {
    static int frame;
    static bool wasMouse;
    static std::string sig, was;
    const bool mouse = fe10_input_mouse_last();
    if (folder == was && mouse == wasMouse && ++frame % 10) return;   /* a new binding: six times a second */
    if (folder != was && !folder.empty()) gMade.clear();
    was = folder, wasMouse = mouse;
    if (folder.empty()) {
        if (!gShown.empty()) hide(), sig.clear();
        gKit = {};   /* a mod built anew is read again */
        return;
    }
    loadKit(folder);
    std::vector<std::vector<Content>> all;
    std::string now;
    for (const Sheet& sh : gKit.sheets) {
        all.emplace_back();
        for (const Cell& c : sh.cells) {
            all.back().push_back(content(c.role));
            for (const std::string& s : all.back().back().in) now += s + "\t";
        }
    }
    if (now == sig || all.empty()) return;
    sig = now;
    auto it = std::find_if(gMade.begin(), gMade.end(), [&](const Made& m) { return m.sig == now; });
    if (it == gMade.end()) {
        Made made{now, {}};
        for (size_t i = 0; i < gKit.sheets.size(); i++) {
            auto im = compose(gKit.sheets[i], all[i]);
            if (!im) return;
            /* with a level of half size: the game draws the sheet with GX_NEAR, stairs in an enlarged one;
             * Aurora filters a replacement of a few levels (patch 0012) */
            auto levels = std::make_shared<std::vector<uint8_t>>(im->px);
            const Img half = scaled(*im, im->w / 2, im->h / 2);
            levels->insert(levels->end(), half.px.begin(), half.px.end());
            made.pics.push_back({im->w, im->h, levels});
        }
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
