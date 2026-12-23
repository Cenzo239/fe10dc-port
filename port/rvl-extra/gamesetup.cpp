/* gamesetup.cpp: where Radiant Dawn.app finds the game files (docs/port/MAC_APP.md).

   The app ships without any game data. On the first start it asks for the player's own copy
   of Fire Emblem: Radiant Dawn (US, game ID RFEE01, revision 1):
     - a disc image (.wbfs, .iso, .rvz, .wia, .ciso, .gcz, ...): played from where it is
       (disc_image.cpp, docs/port/DISC_IMAGE.md), or
     - an already extracted disc (a folder with files/ and sys/, e.g. Dolphin's "Extract Entire
       Disc" or "Data Partition -> Extract Entire Partition"): used where it is, not copied.
   The image or folder is remembered in settings.ini ([game] root = ..., source = ...). Versions
   up to 0.3.0 unpacked an image to <user dir>/game: that folder is still used. Every tree is
   checked before use: sys/boot.bin starts with RFEE01, sys/fst.bin and files/ exist, and
   sys/main.dol has the SHA-1 of the US Rev 1 executable this port is built from.

   Non-interactive (tests): FE10_DISC=<image or folder> replaces the dialogs; errors go to stderr and the process exits. Automated runs (FE10_OFFSCREEN, FE10_BOT, ...) never show a
   dialog either.

   Only CoreFoundation, CommonCrypto and libSystem are used (no Objective-C): the host link
   turns unknown external names into stubs (tools/port/gen_data.py system_symbols()). */
#if (defined(__APPLE__) && !defined(FE10_IOS)) || defined(__linux__)
/* Linux (docs/port/LINUX.md) shares this POSIX code: SHA-1 by fe10/sha1.h instead of CommonCrypto,
   the desktop's file chooser through xdg-desktop-portal (fe10/filedialog.h), SDL message boxes. */
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#include <CoreFoundation/CoreFoundation.h>
#else
#include <SDL3/SDL_messagebox.h>
#include "fe10/sha1.h"
#include "fe10/filedialog.h"
#endif
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <filesystem>
#include <string>
#include <vector>

#include "fe10/disc_image.h"
#include "fe10/mods.h"
#include "fe10/setup.h"

extern char** environ;

namespace {
const char kGameId[] = "RFEE01";
const char kDolSha1[] = "d1b8deabfec5a96bf38945665ffe203867612c1c";   /* US Rev 1 main.dol */

bool isDir(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
bool isFile(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
std::string parentOf(const std::string& p) {
    std::string s = p;
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    size_t i = s.rfind('/');
    return i == std::string::npos ? "." : i == 0 ? "/" : s.substr(0, i);
}
std::string baseOf(const std::string& p) {
    std::string s = p;
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    size_t i = s.rfind('/');
    return i == std::string::npos ? s : s.substr(i + 1);
}

bool automated() {
    static const char* const vars[] = {"FE10_BOT", "FE10_OFFSCREEN", "FE10_FAST", "FE10_HEADLESS", "FE10_AUTOPRESS",
                                       "FE10_QUIT_FRAME", "FE10_INPUT_SIM", "FE10_SHOT"};
    for (const char* v : vars)
        if (getenv(v)) return true;
    return false;
}

#ifndef __linux__
/* argv[0] is looked up in PATH when it has no '/'. Returns the exit status (-1: could not
   start). out: the child's stdout (stderr goes to /dev/null then). */
int run(const std::vector<std::string>& args, std::string* out) {
    std::vector<char*> av;
    for (auto& a : args) av.push_back(const_cast<char*>(a.c_str()));
    av.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    int p[2] = {-1, -1};
    if (out) {
        if (pipe(p) != 0) return -1;
        posix_spawn_file_actions_adddup2(&fa, p[1], 1);
        posix_spawn_file_actions_addclose(&fa, p[0]);
        posix_spawn_file_actions_addclose(&fa, p[1]);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    }
    pid_t pid;
    int rc = posix_spawnp(&pid, av[0], &fa, nullptr, av.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    if (out) {
        close(p[1]);
        if (rc == 0) {
            char buf[4096];
            ssize_t n;
            while ((n = read(p[0], buf, sizeof buf)) > 0) out->append(buf, (size_t)n);
        }
        close(p[0]);
    }
    if (rc != 0) return -1;
    int st = 0;
    while (waitpid(pid, &st, 0) < 0) {
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
#endif

#ifdef __linux__
std::string sha1File(const std::string& path) {
    return fe10_sha1_file_hex(path.c_str());
}
#else
std::string sha1File(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return "";
    CC_SHA1_CTX c;
    CC_SHA1_Init(&c);
    std::vector<unsigned char> buf(1 << 16);
    size_t n;
    while ((n = fread(buf.data(), 1, buf.size(), f)) > 0) CC_SHA1_Update(&c, buf.data(), (CC_LONG)n);
    fclose(f);
    unsigned char d[CC_SHA1_DIGEST_LENGTH];
    CC_SHA1_Final(d, &c);
    char hex[CC_SHA1_DIGEST_LENGTH * 2 + 1];
    for (int i = 0; i < CC_SHA1_DIGEST_LENGTH; i++) snprintf(hex + i * 2, 3, "%02x", d[i]);
    return hex;
}
#endif

std::string regionText(const std::string& id) {
    if (id.size() >= 4 && id.compare(0, 3, "RFE") == 0) {
        switch (id[3]) {
            case 'P': return "the European version (" + id + ")";
            case 'J': return "the Japanese version (" + id + ")";
            default: return "another version (" + id + ")";
        }
    }
    return "not Fire Emblem: Radiant Dawn (game ID " + (id.empty() ? std::string("unknown") : id) + ")";
}

/* A disc tree: <root>/sys/{boot.bin,fst.bin,main.dol} and <root>/files. "" = fine. */
std::string checkTree(const std::string& root, bool full) {
    std::string sys = root + "/sys";
    if (!isDir(root + "/files") || !isFile(sys + "/boot.bin") || !isFile(sys + "/fst.bin") || !isFile(sys + "/main.dol"))
        return "The folder does not look like an extracted Wii disc (it needs files/ and sys/ with boot.bin, fst.bin and main.dol).";
    if (!full) return "";
    char id[7] = {0};
    if (FILE* f = fopen((sys + "/boot.bin").c_str(), "rb")) {
        if (fread(id, 1, 6, f) != 6) id[0] = 0;
        fclose(f);
    }
    if (strcmp(id, kGameId) != 0)
        return "This is " + regionText(id) + ". Only the US version of Fire Emblem: Radiant Dawn (RFEE01) is supported.";
    std::string h = sha1File(sys + "/main.dol");
    if (h != kDolSha1)
        return "This is RFEE01, but its main.dol is not the one of revision 1 (SHA-1 " + h +
               "). Only the US release revision 1 (\"Rev 1\") is supported; other revisions are not.";
    return "";
}

/* the extracted-disc root for a folder the player picked (the root itself, its DATA/
   partition folder, or the files/ or sys/ folder inside it) */
std::string findTree(const std::string& dir) {
    std::string d = dir;
    while (d.size() > 1 && d.back() == '/') d.pop_back();
    std::vector<std::string> cands = {d, d + "/DATA", d + "/P-RFEE"};
    std::string b = baseOf(d);
    if (b == "files" || b == "sys") cands.push_back(parentOf(d));
    for (auto& c : cands)
        if (isDir(c + "/files") && isDir(c + "/sys")) return c;
    return d;
}

#ifdef __linux__
/* ---- dialogs (Linux): SDL message boxes, the desktop's file chooser (fe10/filedialog.h) */
int alert(const std::string& title, const std::string& msg, const char* b0, const char* b1 = nullptr,
          const char* b2 = nullptr, bool stop = false) {
    SDL_MessageBoxButtonData bt[3];
    int n = 0;
    /* SDL lists the buttons as given; ids are the return values */
    bt[n++] = {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, b0};
    if (b2) bt[n++] = {0, 2, b2};
    if (b1) bt[n++] = {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 1, b1};
    SDL_MessageBoxData d = {};
    d.flags = stop ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION;
    d.title = title.c_str();
    d.message = msg.c_str();
    d.numbuttons = n;
    d.buttons = bt;
    int r = -1;
    if (!SDL_ShowMessageBox(&d, &r)) {
        fprintf(stderr, "fe10-setup: %s: %s\n", title.c_str(), msg.c_str());
        return -1;
    }
    return r;
}
/* The desktop's own file chooser (xdg-desktop-portal through SDL, fe10/filedialog.h): one dialog
   for both kinds: a disc image, or sys/main.dol of an extracted disc. "" = cancelled */
std::string choose(bool) {
    static const SDL_DialogFileFilter kFilters[] = {
        {"Wii disc images (.wbfs .iso .rvz .wia .ciso .gcz)", "wbfs;iso;rvz;wia;ciso;gcz;nfs;tgc"},
        {"Extracted disc: sys/main.dol", "dol"},
        {"All files", "*"},
    };
    const char* home = getenv("HOME");
    std::string loc = home ? std::string(home) + "/" : std::string();
    fe10_pick_result r = fe10_pick(SDL_FILEDIALOG_OPENFILE,
                                   "Radiant Dawn: choose your Fire Emblem: Radiant Dawn disc image (US, RFEE01), or sys/main.dol of an extracted disc",
                                   kFilters, 3, loc.empty() ? nullptr : loc.c_str(), "Use This Disc");
    if (r.failed) {
        alert("Radiant Dawn", "The file chooser could not be opened (xdg-desktop-portal is not running).\n\n"
              "Put the path of your disc image into settings.ini in ~/.local/share/Radiant Dawn:\n"
              "[game]\nroot = /path/to/your/disc.wbfs\n\n"
              "or start the game once with FE10_DISC=/path/to/your/disc.wbfs set.", "OK");
        exit(1);
    }
    std::string out = r.path;
    /* sys/main.dol of an extracted disc: the folder above sys/ */
    if (out.size() > 13 && out.compare(out.size() - 13, 13, "/sys/main.dol") == 0) out = out.substr(0, out.size() - 13);
    return out;
}
#else
/* ---- dialogs (CFUserNotification: floats above everything, needs no permissions) */
CFStringRef cf(const std::string& s) { return CFStringCreateWithCString(nullptr, s.c_str(), kCFStringEncodingUTF8); }
/* returns 0 = first button, 1 = second, 2 = third, -1 = closed */
int alert(const std::string& title, const std::string& msg, const char* b0, const char* b1 = nullptr,
          const char* b2 = nullptr, bool stop = false) {
    CFStringRef t = cf(title), m = cf(msg), c0 = cf(b0);
    CFStringRef c1 = b1 ? cf(b1) : nullptr, c2 = b2 ? cf(b2) : nullptr;
    CFOptionFlags r = 0;
    SInt32 rc = CFUserNotificationDisplayAlert(0, stop ? kCFUserNotificationStopAlertLevel : kCFUserNotificationNoteAlertLevel,
                                               nullptr, nullptr, nullptr, t, m, c0, c1, c2, &r);
    for (CFStringRef s : {t, m, c0, c1, c2})
        if (s) CFRelease(s);
    if (rc != 0) return -1;
    switch (r & 3) {
        case kCFUserNotificationDefaultResponse: return 0;
        case kCFUserNotificationAlternateResponse: return 1;
        case kCFUserNotificationOtherResponse: return 2;
        default: return -1;
    }
}
/* file / folder chooser through osascript (standard macOS open dialog); "" = cancelled */
std::string choose(bool folder) {
    std::string script = folder
        ? "POSIX path of (choose folder with prompt \"Choose the extracted Radiant Dawn disc (the folder with files and sys):\")"
        : "POSIX path of (choose file with prompt \"Choose your Fire Emblem: Radiant Dawn disc image (US, RFEE01):\")";
    std::string out;
    if (run({"/usr/bin/osascript", "-e", script}, &out) != 0) return "";
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

#endif

void remember(const std::string& root, const std::string& source) {
    fe10_setting_set("game.root", root.c_str());
    fe10_setting_set("game.source", source.c_str());
    fe10_settings_save();
}
}  // namespace

/* host_main.cpp appBundleSetup: the files/ folder to run from. Exits when the player cancels
   or (non-interactive) when the given disc does not work. */
extern "C" const char* fe10_game_setup(const char* userDir, const char*) {
    static std::string files;
    std::string user = userDir;
    /* 1. the remembered tree, 2. a tree extracted earlier into the user folder */
    std::string root = fe10_setting("game.root", "");
    const char* disc = getenv("FE10_DISC");
    if (!disc || !*disc) {
        for (const std::string& r : {root, user + "/game"}) {
            if (fe10_game_plays_image(r)) {
                files = r;
                return files.c_str();
            }
            if (!r.empty() && checkTree(r, false).empty()) {
                if (r != root) remember(r, fe10_setting("game.source", ""));
                files = r + "/files";
                return files.c_str();
            }
        }
    }
    bool ui = (!disc || !*disc) && !automated();
    if (!ui && (!disc || !*disc)) {
        if (std::string m = fe10_game_problem(); !m.empty()) fprintf(stderr, "fe10-setup: %s\n", m.c_str());
        fprintf(stderr, "fe10-setup: no game files configured; set FE10_DISC=<RFEE01 disc image or extracted folder> "
                        "or start the app normally to choose them\n");
        exit(1);
    }
    std::string msg =
        "Radiant Dawn needs your own copy of Fire Emblem: Radiant Dawn for the Wii "
        "(US version, game ID RFEE01, revision 1). No game data comes with this app.\n\n"
        "Choose a disc image (.wbfs, .iso, .rvz, ...) made from your disc, or a folder with "
        "the extracted disc (files and sys). The game is read from there, so leave the file where it is.";
    for (;;) {
        std::string src;
        bool folder = false;
        if (ui) {
#ifdef __linux__
            /* straight to the desktop's file chooser (its title says what to pick); cancel = quit */
            src = choose(false);
            if (src.empty()) exit(0);
            folder = isDir(src);
#else
            int b = alert("Welcome to Radiant Dawn", msg, "Choose Disc Image…", "Quit", "Choose Extracted Folder…");
            if (b == 1 || b < 0) exit(0);
            folder = b == 2;
            src = choose(folder);
            if (src.empty()) continue;
#endif
        } else {
            src = disc;
            folder = isDir(src);
        }
        std::string err;
        if (folder || isDir(src)) {
            std::string r = findTree(src);
            err = checkTree(r, true);
            if (err.empty()) {
                remember(r, src);
                fprintf(stderr, "fe10-setup: using the extracted disc in %s\n", r.c_str());
                files = r + "/files";
                return files.c_str();
            }
        } else {
            err = fe10_game_play_image(src, files);
            if (err.empty()) return files.c_str();
        }
        fprintf(stderr, "fe10-setup: %s: %s\n", src.c_str(), err.c_str());
        if (!ui) exit(1);
        if (alert("This copy cannot be used", err, "Choose Again", "Quit", nullptr, true) != 0) exit(0);
    }
}

/* ---- for the setup pages (setupui.cpp) ---- */
std::string fe10_game_stored(const std::string& user) {
    std::string root = fe10_setting("game.root", "");
    for (const std::string& r : {root, user + "/game"})
        if (fe10_game_plays_image(r)) return r;
        else if (!r.empty() && checkTree(r, false).empty()) {
            if (r != root) remember(r, fe10_setting("game.source", ""));
            return r + "/files";
        }
    return "";
}
std::string fe10_game_choose(bool folder, std::string& err) {
    err.clear();
#ifdef __linux__
    (void)folder;
    static const SDL_DialogFileFilter kFilters[] = {
        {"Wii disc images (.wbfs .iso .rvz .wia .ciso .gcz)", "wbfs;iso;rvz;wia;ciso;gcz;nfs;tgc"},
        {"Extracted disc: sys/main.dol", "dol"},
        {"All files", "*"},
    };
    const char* home = getenv("HOME");
    std::string loc = home ? std::string(home) + "/" : std::string();
    fe10_pick_result r = fe10_pick(SDL_FILEDIALOG_OPENFILE,
                                   folder ? "Choose sys/main.dol of your extracted Fire Emblem: Radiant Dawn disc"
                                          : "Choose your Fire Emblem: Radiant Dawn disc image (US, RFEE01)",
                                   kFilters, 3, loc.empty() ? nullptr : loc.c_str(), "Use This Disc");
    if (r.failed) {
        err = "The file chooser could not be opened (xdg-desktop-portal is not running). Put the path of your disc "
              "image into settings.ini ([game] root = /path/to/disc.wbfs) or start the game once with FE10_DISC set.";
        return "";
    }
    std::string out = r.path;
    if (out.size() > 13 && out.compare(out.size() - 13, 13, "/sys/main.dol") == 0) out = out.substr(0, out.size() - 13);
    return out;
#else
    return choose(folder);
#endif
}
std::string fe10_game_check(const std::string& path) {
    if (isDir(path)) return checkTree(findTree(path), true);
    return fe10_disc_check(path);
}
bool fe10_game_is_image(const std::string& path) { return !isDir(path); }
void fe10_game_remember(const std::string& root, const std::string& source) { remember(root, source); }
std::string fe10_game_use(const std::string& path, std::string& files) {
    if (isDir(path)) {
        std::string r = findTree(path), err = checkTree(r, true);
        if (!err.empty()) return err;
        remember(r, path);
        fprintf(stderr, "fe10-setup: using the extracted disc in %s\n", r.c_str());
        files = r + "/files";
        return "";
    }
    return fe10_game_play_image(path, files);
}
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include "winfolder.h"
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <filesystem>
#include <string>
#include <vector>

#include "fe10/disc_image.h"
#include "fe10/mods.h"
#include "fe10/setup.h"

namespace {
namespace fs = std::filesystem;
const char kGameId[] = "RFEE01";
const char kDolSha1[] = "d1b8deabfec5a96bf38945665ffe203867612c1c";   /* US Rev 1 main.dol */

bool isDir(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}
bool isFile(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}
std::string trimSlash(std::string s) {
    while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) {
        if (s.size() == 3 && s[1] == ':') break;
        s.pop_back();
    }
    return s;
}
std::string parentOf(const std::string& p) {
    std::string s = trimSlash(p);
    size_t i = s.find_last_of("/\\");
    return i == std::string::npos ? "." : i == 0 ? "/" : s.substr(0, i);
}
std::string baseOf(const std::string& p) {
    std::string s = trimSlash(p);
    size_t i = s.find_last_of("/\\");
    return i == std::string::npos ? s : s.substr(i + 1);
}

bool automated() {
    static const char* const vars[] = {"FE10_BOT", "FE10_OFFSCREEN", "FE10_FAST", "FE10_HEADLESS", "FE10_AUTOPRESS",
                                       "FE10_QUIT_FRAME", "FE10_INPUT_SIM", "FE10_SHOT"};
    for (const char* v : vars)
        if (getenv(v)) return true;
    return false;
}

std::string sha1File(const std::string& path) {
    HMODULE bc = LoadLibraryA("bcrypt.dll");
    if (!bc) return "";
    using OpenAlgFn = NTSTATUS(WINAPI*)(BCRYPT_ALG_HANDLE*, LPCWSTR, LPCWSTR, ULONG);
    using CloseAlgFn = NTSTATUS(WINAPI*)(BCRYPT_ALG_HANDLE, ULONG);
    using CreateHashFn = NTSTATUS(WINAPI*)(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE*, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
    using HashDataFn = NTSTATUS(WINAPI*)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
    using FinishHashFn = NTSTATUS(WINAPI*)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
    using DestroyHashFn = NTSTATUS(WINAPI*)(BCRYPT_HASH_HANDLE);
    auto pOpen = (OpenAlgFn)GetProcAddress(bc, "BCryptOpenAlgorithmProvider");
    auto pClose = (CloseAlgFn)GetProcAddress(bc, "BCryptCloseAlgorithmProvider");
    auto pCreate = (CreateHashFn)GetProcAddress(bc, "BCryptCreateHash");
    auto pData = (HashDataFn)GetProcAddress(bc, "BCryptHashData");
    auto pFinish = (FinishHashFn)GetProcAddress(bc, "BCryptFinishHash");
    auto pDestroy = (DestroyHashFn)GetProcAddress(bc, "BCryptDestroyHash");
    if (!pOpen || !pClose || !pCreate || !pData || !pFinish || !pDestroy) return "";

    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return "";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (pOpen(&alg, BCRYPT_SHA1_ALGORITHM, nullptr, 0) < 0) { fclose(f); return ""; }
    if (pCreate(alg, &hash, nullptr, 0, nullptr, 0, 0) < 0) { pClose(alg, 0); fclose(f); return ""; }
    std::vector<unsigned char> buf(1 << 16);
    size_t n;
    while ((n = fread(buf.data(), 1, buf.size(), f)) > 0) pData(hash, buf.data(), (ULONG)n, 0);
    fclose(f);
    unsigned char d[20]{};
    NTSTATUS st = pFinish(hash, d, sizeof d, 0);
    pDestroy(hash);
    pClose(alg, 0);
    if (st < 0) return "";
    char hex[41];
    for (int i = 0; i < 20; i++) snprintf(hex + i * 2, 3, "%02x", d[i]);
    return hex;
}

std::string regionText(const std::string& id) {
    if (id.size() >= 4 && id.compare(0, 3, "RFE") == 0) {
        switch (id[3]) {
            case 'P': return "the European version (" + id + ")";
            case 'J': return "the Japanese version (" + id + ")";
            default: return "another version (" + id + ")";
        }
    }
    return "not Fire Emblem: Radiant Dawn (game ID " + (id.empty() ? std::string("unknown") : id) + ")";
}

std::string checkTree(const std::string& root, bool full) {
    std::string sys = root + "/sys";
    if (!isDir(root + "/files") || !isFile(sys + "/boot.bin") || !isFile(sys + "/fst.bin") || !isFile(sys + "/main.dol"))
        return "The folder does not look like an extracted Wii disc (it needs files/ and sys/ with boot.bin, fst.bin and main.dol).";
    if (!full) return "";
    char id[7] = {0};
    if (FILE* f = fopen((sys + "/boot.bin").c_str(), "rb")) {
        if (fread(id, 1, 6, f) != 6) id[0] = 0;
        fclose(f);
    }
    if (strcmp(id, kGameId) != 0)
        return "This is " + regionText(id) + ". Only the US version of Fire Emblem: Radiant Dawn (RFEE01) is supported.";
    std::string h = sha1File(sys + "/main.dol");
    if (!h.empty() && h != kDolSha1)
        return "This is RFEE01, but its main.dol is not the one of revision 1 (SHA-1 " + h +
               "). Only the US release revision 1 (\"Rev 1\") is supported; other revisions are not.";
    return "";
}

std::string findTree(const std::string& dir) {
    std::string d = trimSlash(dir);
    std::vector<std::string> cands = {d, d + "/DATA", d + "/P-RFEE"};
    std::string b = baseOf(d);
    if (b == "files" || b == "sys") cands.push_back(parentOf(d));
    for (auto& c : cands)
        if (isDir(c + "/files") && isDir(c + "/sys")) return c;
    return d;
}

std::string choose(bool folder) {
    if (folder) return fe10_win_pick_folder("Choose the extracted Radiant Dawn disc (the folder with files and sys)");
    HMODULE cd = LoadLibraryA("comdlg32.dll");
    if (!cd) return "";
    using OpenFn = BOOL(WINAPI*)(LPOPENFILENAMEA);
    auto pOpen = (OpenFn)GetProcAddress(cd, "GetOpenFileNameA");
    if (!pOpen) return "";
    char file[MAX_PATH] = "";
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "Wii Disc Images (*.wbfs;*.iso;*.rvz;*.wia;*.ciso;*.gcz)\0*.wbfs;*.iso;*.rvz;*.wia;*.ciso;*.gcz\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrTitle = "Choose your Fire Emblem: Radiant Dawn disc image (US, RFEE01)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return pOpen(&ofn) ? std::string(file) : std::string();
}

void remember(const std::string& root, const std::string& source) {
    fe10_setting_set("game.root", root.c_str());
    fe10_setting_set("game.source", source.c_str());
    fe10_settings_save();
}
}  // namespace

extern "C" const char* fe10_game_setup(const char* userDir, const char*) {
    static std::string files;
    std::string user = userDir ? userDir : fe10_user_dir();
    std::string root = fe10_setting("game.root", "");
    const char* disc = getenv("FE10_DISC");
    if (!disc || !*disc) {
        for (const std::string& r : {root, user + "/game"}) {
            if (fe10_game_plays_image(r)) {
                files = r;
                return files.c_str();
            }
            if (!r.empty() && checkTree(r, false).empty()) {
                if (r != root) remember(r, fe10_setting("game.source", ""));
                files = r + "/files";
                return files.c_str();
            }
        }
    }
    bool ui = (!disc || !*disc) && !automated();
    if (!ui && (!disc || !*disc)) {
        if (std::string m = fe10_game_problem(); !m.empty()) fprintf(stderr, "fe10-setup: %s\n", m.c_str());
        fprintf(stderr, "fe10-setup: no game files configured; set FE10_DISC=<RFEE01 disc image or extracted folder> "
                        "or start the app normally to choose them\n");
        exit(1);
    }
    std::string msg =
        "Radiant Dawn needs your own copy of Fire Emblem: Radiant Dawn for the Wii "
        "(US version, game ID RFEE01, revision 1). No game data comes with this app.\n\n"
        "Yes: Choose a disc image (.wbfs, .iso, .rvz, ...)\n"
        "No: Choose an already extracted disc folder (files and sys)\n"
        "Cancel: Quit\n\n"
        "The game is read from there, so leave the file where it is.";
    for (;;) {
        std::string src;
        bool folder = false;
        if (ui) {
            int b = MessageBoxA(nullptr, msg.c_str(), "Welcome to Radiant Dawn", MB_YESNOCANCEL | MB_ICONINFORMATION);
            if (b == IDCANCEL || b == 0) exit(0);
            folder = (b == IDNO);
            src = choose(folder);
            if (src.empty()) continue;
        } else {
            src = disc;
            folder = isDir(src);
        }
        std::string err;
        if (folder || isDir(src)) {
            std::string r = findTree(src);
            err = checkTree(r, true);
            if (err.empty()) {
                remember(r, src);
                fprintf(stderr, "fe10-setup: using the extracted disc in %s\n", r.c_str());
                files = r + "/files";
                return files.c_str();
            }
        } else {
            err = fe10_game_play_image(src, files);
            if (err.empty()) return files.c_str();
        }
        fprintf(stderr, "fe10-setup: %s: %s\n", src.c_str(), err.c_str());
        if (!ui) exit(1);
        if (MessageBoxA(nullptr, err.c_str(), "This copy cannot be used", MB_RETRYCANCEL | MB_ICONERROR) != IDRETRY)
            exit(0);
    }
}

/* ---- for the setup pages (setupui.cpp) ---- */
std::string fe10_game_stored(const std::string& user) {
    std::string root = fe10_setting("game.root", "");
    for (const std::string& r : {root, user + "/game"})
        if (fe10_game_plays_image(r)) return r;
        else if (!r.empty() && checkTree(r, false).empty()) {
            if (r != root) remember(r, fe10_setting("game.source", ""));
            return r + "/files";
        }
    return "";
}
std::string fe10_game_choose(bool folder, std::string& err) {
    err.clear();
    return choose(folder);
}
std::string fe10_game_check(const std::string& path) {
    if (isDir(path)) return checkTree(findTree(path), true);
    return fe10_disc_check(path);
}
bool fe10_game_is_image(const std::string& path) { return !isDir(path); }
void fe10_game_remember(const std::string& root, const std::string& source) { remember(root, source); }
std::string fe10_game_use(const std::string& path, std::string& files) {
    if (isDir(path)) {
        std::string r = findTree(path), err = checkTree(r, true);
        if (!err.empty()) return err;
        remember(r, path);
        fprintf(stderr, "fe10-setup: using the extracted disc in %s\n", r.c_str());
        files = r + "/files";
        return "";
    }
    return fe10_game_play_image(path, files);
}
#endif

#if !defined(FE10_IOS)
/* ---- playing from the disc image, the same on every platform ---- */
bool fe10_game_plays_image(const std::string& root) {
    std::error_code ec;
    if (root.empty() || !std::filesystem::is_regular_file(std::filesystem::u8path(root), ec)) return false;
    const std::string err = fe10_disc_check(root);
    if (!err.empty()) fprintf(stderr, "fe10-setup: %s: %s\n", root.c_str(), err.c_str());
    return err.empty();
}
std::string fe10_game_play_image(const std::string& path, std::string& files) {
    std::string err = fe10_disc_check(path);
    if (!err.empty()) return err;
    std::error_code ec;
    std::string p = std::filesystem::absolute(std::filesystem::u8path(path), ec).lexically_normal().u8string();   /* the working folder changes later */
    if (ec) p = path;
    fe10_game_remember(p, p);
    fprintf(stderr, "fe10-setup: playing from the disc image %s\n", p.c_str());
    files = p;
    return "";
}
std::string fe10_game_problem(void) {
    const std::string root = fe10_setting("game.root", "");
    std::error_code ec;
    if (root.empty()) return "";
    if (std::filesystem::is_regular_file(std::filesystem::u8path(root), ec)) return fe10_disc_check(root);
    if (std::filesystem::exists(std::filesystem::u8path(root), ec)) return "";
    return "Your game is no longer at " + root + ". Choose it again, or connect the drive it is on and start the game again.";
}
#endif
