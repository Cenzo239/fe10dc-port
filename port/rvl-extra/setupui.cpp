/* setupui.cpp: the pages the app shows in its own window before the game starts
 * (docs/port/RELEASE.md "First start"), in the look of the Path of Radiance port's pages, the
 * same on every platform:
 *   1. "Your game disc"        when no usable disc is stored (settings.ini game.root)
 *   2. "Unpacking your disc"   a disc image is extracted once to <user dir>/game (dtk)
 *   3. "Mods from your disc"   on the first start (settings.ini mods.setup unset; modbuild.cpp)
 * They run on the main thread, with Aurora frames of their own (gx_aurora.cpp
 * fe10_gfx_setup_frame); no game code has run yet. Afterwards the window becomes the game's
 * (size, fullscreen) and the mod folder is scanned, so mods built here need no restart.
 * Automated runs and FE10_DISC never show them (gamesetup.cpp fe10_game_setup as before).
 *
 * Also here: the light look of these pages, which the mod builder's window in the game uses too.
 * Fonts come from the system (nothing is shipped for it), else the package's, else ImGui's own.
 */
#include <imgui.h>
#include <imgui_internal.h>

#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <aurora/aurora.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#ifdef _WIN32
#include <io.h>
#define access _access
#define R_OK 4
#else
#include <unistd.h>
#endif

#include "fe10/mods.h"
#include "fe10/setup.h"

extern "C" {
int fe10_gfx_setup_open(int argc, char** argv);   /* gx_aurora.cpp */
int fe10_gfx_setup_frame(void (*draw)(void));
const char* fe10_game_setup(const char* userDir, const char* exeDir);   /* gamesetup.cpp */
}

namespace fe10ui {
namespace {
ImFont* gFonts[kFonts];
float gFooterX;

constexpr ImU32 kBack = IM_COL32(27, 38, 62, 255), kPanel = IM_COL32(250, 248, 243, 255),
                kInk = IM_COL32(28, 33, 46, 255), kGrey = IM_COL32(88, 94, 110, 255),
                kLine = IM_COL32(198, 196, 188, 255), kWhite = IM_COL32(255, 255, 255, 255),
                kAccent = IM_COL32(38, 84, 156, 255), kAccentHi = IM_COL32(52, 103, 182, 255),
                kAccentLo = IM_COL32(28, 66, 126, 255), kHover = IM_COL32(232, 239, 250, 255),
                kPress = IM_COL32(214, 226, 245, 255), kErr = IM_COL32(150, 32, 28, 255),
                kErrBack = IM_COL32(252, 232, 228, 255);

ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
float density() {
    SDL_Window* w = aurora_get_window();
    float d = w ? SDL_GetWindowPixelDensity(w) : 1.f;
    return d > 0.f ? d : 1.f;
}
}  // namespace

static float testScale(void) {
    static const float s = getenv("FE10_SETUP_SCALE") ? (float)atof(getenv("FE10_SETUP_SCALE")) : 0.f;
    return s >= 1.f && s <= 4.f ? s : 0.f;
}
float scale(void) {
    if (float t = testScale(); t > 0.f) return t;
    SDL_Window* w = aurora_get_window();
    float s = w ? SDL_GetWindowDisplayScale(w) / density() : 1.f;
    return s < 1.f ? 1.f : s > 4.f ? 4.f : s;
}

void initFonts(void) {
    ImFontAtlas* at = ImGui::GetIO().Fonts;
    ImGui::GetIO().FontDefault = at->AddFontDefault();   /* the overlay menu's, as before */
    static const struct { const char *regular, *bold; } files[] = {
#if defined(_WIN32)
        /* as on the Mac; Segoe UI has taller lines, so its letters are smaller at the same size */
        {"C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/arialbd.ttf"},
        {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/seguisb.ttf"},
#elif defined(__APPLE__)
        {"/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Supplemental/Arial Bold.ttf"},
        {"/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/Helvetica.ttc"},
#else
        /* Liberation Sans has the metrics of Arial: the pages look as on the Mac */
        {"/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
         "/usr/share/fonts/liberation/LiberationSans-Bold.ttf"},
        {"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
         "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"},
        {"/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
         "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf"},
        {"/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
         "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf"},
        {"/usr/share/fonts/liberation-sans-fonts/LiberationSans-Regular.ttf",
         "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf"},
        {"/usr/share/fonts/noto/NotoSans-Regular.ttf", "/usr/share/fonts/noto/NotoSans-Bold.ttf"},
        {"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"},
        {"/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"},
        {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"},
#endif
    };
    std::string reg, bold;
    for (auto& f : files)
        if (access(f.regular, R_OK) == 0) {
            reg = f.regular;
            bold = access(f.bold, R_OK) == 0 ? f.bold : f.regular;
            break;
        }
    if (reg.empty()) {   /* a font the package ships (modbuilder/fonts), else ImGui's own */
        std::string f = fe10_modbuilder_dir();
        if (!f.empty() && access((f + "/fonts/latin.otf").c_str(), R_OK) == 0) reg = bold = f + "/fonts/latin.otf";
    }
    static const ImWchar ranges[] = {0x20, 0x17F, 0x2010, 0x2026, 0};
    static const float px[kFonts] = {22.f, 19.f, 22.f, 37.f};
    for (int i = 0; i < kFonts; i++) {
        ImFontConfig c;
        c.RasterizerDensity = density();
        c.SizePixels = px[i] * scale();
        const std::string& f = i >= Heading ? bold : reg;
        gFonts[i] = f.empty() ? nullptr : at->AddFontFromFileTTF(f.c_str(), c.SizePixels, &c, ranges);
        if (!gFonts[i]) gFonts[i] = at->AddFontDefault(&c);
    }
}

Look::Look() {
    ImGuiStyle& st = ImGui::GetStyle();
    old = new ImGuiStyle(st);
    const float s = scale();
    st = ImGuiStyle();
    ImGui::StyleColorsLight(&st);
    st.WindowPadding = ImVec2(0, 0);
    st.FramePadding = ImVec2(16 * s, 9 * s);
    st.ItemSpacing = ImVec2(10 * s, 7 * s);
    st.ItemInnerSpacing = ImVec2(10 * s, 6 * s);
    st.IndentSpacing = 34 * s;
    st.ScrollbarSize = 14 * s;
    st.WindowBorderSize = 0;
    st.WindowRounding = st.ChildRounding = 10 * s;
    st.ChildBorderSize = 0;
    st.FrameRounding = 6 * s;
    st.FrameBorderSize = s;
    st.DisabledAlpha = 0.45f;
    auto& c = st.Colors;
    c[ImGuiCol_Text] = v4(kInk);
    c[ImGuiCol_TextDisabled] = v4(kGrey);
    c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = v4(kPanel);
    c[ImGuiCol_Border] = v4(kLine);
    c[ImGuiCol_FrameBg] = v4(kWhite);
    c[ImGuiCol_FrameBgHovered] = v4(kHover);
    c[ImGuiCol_FrameBgActive] = v4(kPress);
    c[ImGuiCol_CheckMark] = v4(kAccent);
    c[ImGuiCol_NavCursor] = v4(kAccentHi);
    ImGui::PushFont(gFonts[Body]);   /* null: the default font */
}
Look::~Look() {
    ImGui::PopFont();
    ImGui::GetStyle() = *(ImGuiStyle*)old;
    delete (ImGuiStyle*)old;
}

void beginPanel(const char* title, bool wholeWindow) {
    const float s = scale();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    const ImVec2 size(std::min(880 * s, ds.x - 24 * s), std::min(596 * s, ds.y - 24 * s));
    if (wholeWindow) {
        ImGui::PushStyleColor(ImGuiCol_WindowBg, kBack);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ds);
        ImGui::Begin("##setup", nullptr, fl);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        ImGui::SetCursorPos(ImVec2((ds.x - size.x) * 0.5f, (ds.y - size.y) * 0.5f));
    } else {
        ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ds, IM_COL32(0, 0, 0, 120));
        ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("##modbuild", nullptr, fl);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(36 * s, 28 * s));
    ImGui::BeginChild("panel", size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImGui::PushFont(gFonts[Title]);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    gap(4);
    /* the content scrolls when the window is small; the footer stays */
    ImGui::BeginChild("content", ImVec2(0, -(ImGui::GetFrameHeight() + 22 * s)), ImGuiChildFlags_NavFlattened);
}
void beginFooter(void) {
    const float s = scale();
    ImGui::EndChild();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y), kLine, s);
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 28 * s - ImGui::GetFrameHeight());
    gFooterX = ImGui::GetCursorPosX() + w;
}
void endPanel(void) {
    ImGui::Dummy(ImVec2(0, 0));   /* the footer moved the cursor */
    ImGui::EndChild();
    ImGui::End();
}

void gap(float units) { ImGui::Dummy(ImVec2(0, units * scale())); }
void text(const char* s) {
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextUnformatted(s);
    ImGui::PopTextWrapPos();
}
void hint(const char* s) {
    ImGui::PushFont(gFonts[Small]);
    ImGui::PushStyleColor(ImGuiCol_Text, kGrey);
    text(s);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}
void heading(const char* s) {
    ImGui::PushFont(gFonts[Heading]);
    ImGui::TextUnformatted(s);
    ImGui::PopFont();
}
void error(const char* s) {
    const float k = scale();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kErrBack);
    ImGui::PushStyleColor(ImGuiCol_Text, kErr);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 10 * k));
    ImGui::PushID(s);
    ImGui::BeginChild("error", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    text(s);
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}
void progress(const char* name, float f, const char* state, bool failed) {
    const float s = scale(), w = ImGui::GetContentRegionAvail().x, x = ImGui::GetCursorPosX();
    ImGui::TextUnformatted(name);
    ImGui::SameLine(x + w - ImGui::CalcTextSize(state).x);
    ImGui::PushStyleColor(ImGuiCol_Text, failed ? kErr : kGrey);
    ImGui::TextUnformatted(state);
    ImGui::PopStyleColor();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = 8 * s, r = h * 0.5f;
    f = f < 0.f ? 0.f : f > 1.f ? 1.f : f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(222, 220, 212, 255), r);
    if (f > 0.f) dl->AddRectFilled(p, ImVec2(p.x + std::max(h, w * f), p.y + h), failed ? kErr : kAccent, r);
    ImGui::Dummy(ImVec2(w, h + 8 * s));
}
bool button(const char* label, ButtonKind kind) {
    const bool pr = kind == Primary;
    ImGui::PushStyleColor(ImGuiCol_Button, pr ? kAccent : kWhite);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pr ? kAccentHi : kHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, pr ? kAccentLo : kPress);
    ImGui::PushStyleColor(ImGuiCol_Text, pr ? kWhite : kInk);
    ImGui::PushStyleColor(ImGuiCol_Border, pr ? kAccent : IM_COL32(150, 152, 160, 255));
    const bool hit = ImGui::Button(label);
    if (pr) ImGui::SetItemDefaultFocus();
    ImGui::PopStyleColor(5);
    return hit;
}
bool footerButton(const char* label, ButtonKind kind) {
    const float w = ImGui::CalcTextSize(label, nullptr, true).x + 2 * ImGui::GetStyle().FramePadding.x;
    const ImVec2 p = ImGui::GetCursorPos();
    gFooterX -= w;
    ImGui::SetCursorPosX(gFooterX);
    const bool hit = button(label, kind);
    gFooterX -= ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetCursorPos(p);
    return hit;
}
bool footerLeft(const char* label) {
    const ImVec2 p = ImGui::GetCursorPos();
    const bool hit = button(label, Secondary);
    ImGui::SetCursorPos(p);
    return hit;
}

bool autoPress(const char* what) {
    struct Seen { int last = -2, frames = 0; };
    static std::map<std::string, Seen> seen;
    const char* e = getenv("FE10_SETUP_AUTO");
    if (!e || !strstr(e, what)) return false;
    Seen& s = seen[what];
    const int now = ImGui::GetFrameCount();
    if (now - s.last > 1) s.frames = 0;   /* shown again */
    s.last = now;
    const char* d = getenv("FE10_SETUP_AUTO_DELAY");
    if (++s.frames != (d && *d ? atoi(d) : 300)) return false;
    fprintf(stderr, "fe10-setup: FE10_SETUP_AUTO presses %s\n", what);
    return true;
}
}  // namespace fe10ui

namespace {
std::string gUser, gExe;

/* ---- the disc: dialog, check and extraction on a worker thread ---- */
std::atomic<int> gWork{0};   /* 0 idle, 1 dialog, 2 checking / extracting, 3 result ready */
std::mutex gLock;
std::string gPath, gErr, gFiles;   /* under gLock */
std::atomic<double> gDone{0}, gTotal{0};
bool gCancel;

void pickDisc(bool folder) {
    if (gWork.exchange(1)) return;
    std::thread([folder] {
        std::string err, path, files;
        if (const char* t = getenv("FE10_SETUP_PICK"); t && *t) path = t;   /* tests: instead of the dialog */
        else path = fe10_game_choose(folder, err);
        if (path.empty()) {
            std::lock_guard<std::mutex> g(gLock);
            gErr = err;
            gPath.clear();
            gWork = 3;
            return;
        }
        {
            std::lock_guard<std::mutex> g(gLock);
            gPath = path;
        }
        gDone = 0, gTotal = 0, gCancel = false;
        gWork = 2;
        err = fe10_game_use(path, gUser, gExe, files, [](double d, double t) { gDone = d, gTotal = t; }, &gCancel);
        std::lock_guard<std::mutex> g(gLock);
        gErr = err, gFiles = err.empty() ? files : "";
        gWork = 3;
    }).detach();
}

std::string gDiscError;
std::string gResult;   /* the files/ folder chosen */

bool extractPage() {
    const double d = gDone.load(), t = gTotal.load();
    std::string path;
    {
        std::lock_guard<std::mutex> g(gLock);
        path = gPath;
    }
    const bool image = fe10_game_is_image(path);
    fe10ui::beginPanel(image ? "Unpacking your disc" : "Checking your disc", true);
    if (image) {
        fe10ui::text("The game files are copied once from your disc image into the game's own folder "
                     "(about 3 GB). This takes a minute or two.");
        fe10ui::gap(8);
        char st[64];
        const float f = t > 0 ? (float)(d / t) : 0.f;
        if (t > 0) snprintf(st, sizeof st, "%.1f of %.1f GB", d / 1e9, t / 1e9);
        else snprintf(st, sizeof st, "Checking...");
        fe10ui::progress("Game files", f, st, false);
        fe10ui::gap(4);
        fe10ui::hint(("From " + path).c_str());
        fe10ui::hint(("To " + gUser + "/game").c_str());
    } else {
        fe10ui::text("Checking the folder...");
        fe10ui::gap(4);
        fe10ui::hint(path.c_str());
    }
    fe10ui::beginFooter();
    if (image && (fe10ui::footerButton("Cancel", fe10ui::Secondary) || fe10ui::autoPress("cancel"))) gCancel = true;
    fe10ui::endPanel();
    return false;
}

/* true = a usable disc was chosen (gResult) */
bool discPage() {
    if (gWork.load() == 3) {
        std::lock_guard<std::mutex> g(gLock);
        gWork = 0;
        if (!gFiles.empty()) {
            gResult = gFiles;
            return true;
        }
        gDiscError = gErr == "Stopped." ? "" : gErr;
    }
    if (gWork.load() == 2) return extractPage();
    const bool busy = gWork.load() != 0;
    fe10ui::beginPanel("Your game disc", true);
    fe10ui::text("This port needs your own copy of Fire Emblem: Radiant Dawn for the Wii "
                 "(US release RFEE01, revision 1). You can use either of these:");
    fe10ui::gap(8);
    fe10ui::heading("A disc image");
    fe10ui::hint("A .wbfs, .iso, .rvz, .wia, .ciso or .gcz file made from your disc. It is unpacked once into the "
                 "game's folder (about 3 GB).");
    fe10ui::gap(4);
    fe10ui::heading("An extracted disc");
    fe10ui::hint("The folder with files and sys in it, as Dolphin makes it with Extract Entire Disc. "
                 "It is used where it is, without a copy.");
    fe10ui::gap(8);
    fe10ui::text("Your disc is only read. Nothing on it is changed, and the game remembers where it is.");
    if (!gDiscError.empty()) {
        fe10ui::gap(8);
        fe10ui::error(gDiscError.c_str());
    }
    fe10ui::beginFooter();
    ImGui::BeginDisabled(busy);
    bool image = fe10ui::footerButton("Choose Disc Image...", fe10ui::Primary);
    bool folder = fe10ui::footerButton("Choose Extracted Folder...", fe10ui::Secondary);
    ImGui::EndDisabled();
    if (fe10ui::footerLeft("Quit")) {
        fflush(nullptr);
        _exit(0);
    }
    if (!busy) {
        image |= fe10ui::autoPress("disc");
        folder |= fe10ui::autoPress("folder");
        if (image || folder) pickDisc(folder && !image);
    }
    fe10ui::endPanel();
    return false;
}

bool (*gPage)(void);
bool gDonePage;
void drawPage() {
    if (!ImGui::GetCurrentContext() || !GImGui->WithinFrameScope) return;
    fe10ui::Look look;
    if (!gDonePage) gDonePage = gPage();
}
void runPage(bool (*page)(void)) {
    gPage = page;
    gDonePage = false;
    while (!gDonePage) {
        if (!fe10_gfx_setup_frame(drawPage)) {
            fprintf(stderr, "fe10-setup: window closed\n");
            gCancel = true;
            fe10_modbuild_stop();
            fflush(nullptr);
            _exit(0);
        }
        SDL_Delay(4);
    }
}
bool automated() {
    static const char* const vars[] = {"FE10_BOT", "FE10_OFFSCREEN", "FE10_FAST", "FE10_HEADLESS", "FE10_AUTOPRESS",
                                       "FE10_QUIT_FRAME", "FE10_INPUT_SIM", "FE10_SHOT", "FE10_DISC"};
    for (const char* v : vars)
        if (getenv(v) && *getenv(v)) return true;
    return false;
}
bool modsPageDue() {
    const char* s = fe10_setting("mods.setup", "");
    return !(s && *s) && !getenv("FE10_NO_MODS_SETUP");
}
}  // namespace

std::string gSetupFiles;   /* modbuild.cpp: the files/ folder the mods are built from */

const char* fe10_setup_run(int argc, char** argv, const char* userDir, const char* exeDir) {
    static std::string files;
    gUser = userDir ? userDir : fe10_user_dir();
    gExe = exeDir ? exeDir : ".";
    if (automated()) return fe10_game_setup(gUser.c_str(), gExe.c_str());
    files = fe10_game_stored(gUser);
    if (!files.empty() && !modsPageDue()) return files.c_str();
    fe10_gfx_setup_open(argc, argv);
    if (files.empty()) {
        fprintf(stderr, "fe10-setup: page: disc\n");
        runPage(discPage);
        files = gResult;
    }
    gSetupFiles = files;
    if (modsPageDue()) {
        fprintf(stderr, "fe10-setup: page: mods\n");
        runPage(fe10_modbuild_setup_page);
    }
    fprintf(stderr, "fe10-setup: done\n");
    return files.c_str();
}
