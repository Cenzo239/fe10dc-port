/* gamesetup.cpp: where Radiant Dawn.app finds the game files (docs/port/MAC_APP.md).

   The app ships without any game data. On the first start it asks for the player's own copy
   of Fire Emblem: Radiant Dawn (US, game ID RFEE01, revision 1):
     - a disc image (.wbfs, .iso, .rvz, .wia, .ciso, .gcz, ...): checked with `dtk disc info`,
       then extracted with `dtk disc extract` into <user dir>/game (about 2.9 GB), or
     - an already extracted disc (a folder with files/ and sys/, e.g. Dolphin's "Extract Entire
       Disc" or "Data Partition -> Extract Entire Partition"): used where it is, not copied.
   The folder is remembered in settings.ini ([game] root = ..., source = ...). Every tree is
   checked before use: sys/boot.bin starts with RFEE01, sys/fst.bin and files/ exist, and
   sys/main.dol has the SHA-1 of the US Rev 1 executable this port is built from.

   Non-interactive (tests): FE10_DISC=<image or folder> replaces the dialogs; errors go to
   stderr and the process exits. Automated runs (FE10_OFFSCREEN, FE10_BOT, ...) never show a
   dialog either.

   Only CoreFoundation, CommonCrypto and libSystem are used (no Objective-C): the host link
   turns unknown external names into stubs (tools/port/gen_data.py system_symbols()). */
#if defined(__APPLE__) && !defined(FE10_IOS)
#include <CommonCrypto/CommonDigest.h>
#include <CoreFoundation/CoreFoundation.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <memory>
#include <string>
#include <vector>

#include "fe10/mods.h"

extern char** environ;

namespace {
const char kGameId[] = "RFEE01";
const char kDolSha1[] = "d1b8deabfec5a96bf38945665ffe203867612c1c";   /* US Rev 1 main.dol */
const double kNeedBytes = 3.2e9;                                       /* extracted disc + margin */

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

std::string findDtk(const std::string& exeDir) {
    if (const char* e = getenv("FE10_DTK"); e && *e) return e;
    for (std::string c : {exeDir + "/../Helpers/dtk", exeDir + "/dtk"})
        if (access(c.c_str(), X_OK) == 0) return c;
    return "dtk";   /* PATH */
}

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

struct Notice {   /* a "please wait" note while dtk extracts */
    CFUserNotificationRef n = nullptr;
    Notice(const std::string& title, const std::string& msg) {
        const void* k[] = {kCFUserNotificationAlertHeaderKey, kCFUserNotificationAlertMessageKey};
        CFStringRef t = cf(title), m = cf(msg);
        const void* v[] = {t, m};
        CFDictionaryRef d = CFDictionaryCreate(nullptr, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        SInt32 err = 0;
        n = CFUserNotificationCreate(nullptr, 0, kCFUserNotificationNoteAlertLevel | kCFUserNotificationNoDefaultButtonFlag, &err, d);
        CFRelease(d);
        CFRelease(t);
        CFRelease(m);
    }
    ~Notice() {
        if (n) {
            CFUserNotificationCancel(n);
            CFRelease(n);
        }
    }
};

void removeTree(const std::string& p) {
    if (isDir(p)) run({"/bin/rm", "-rf", p}, nullptr);
}

/* Image -> <user>/game. Returns "" or an error text. */
std::string extractImage(const std::string& image, const std::string& user, const std::string& dtk, bool ui) {
    std::string info;
    int rc = run({dtk, "disc", "info", image}, &info);
    if (rc == -1)
        return "The disc tool (dtk) could not be started. It is normally inside the app (Contents/Helpers/dtk); "
               "rebuild the app with tools/macos/make_app.sh.";
    if (rc != 0) return "This file could not be read as a Wii disc image.";
    std::string id, rev;
    if (size_t i = info.find("Game ID: "); i != std::string::npos) id = info.substr(i + 9, 6);
    if (size_t i = info.find("Revision "); i != std::string::npos) rev = info.substr(i + 9, info.find('\n', i) - i - 9);
    if (id != kGameId)
        return "This disc is " + regionText(id) + ". Only the US version of Fire Emblem: Radiant Dawn (RFEE01) is supported.";
    if (rev != "1")
        return "This is RFEE01 revision " + (rev.empty() ? std::string("?") : rev) +
               ". Only the US release revision 1 (\"Rev 1\") is supported; other revisions are not.";
    struct statfs fs;
    if (statfs(user.c_str(), &fs) == 0 && (double)fs.f_bavail * fs.f_bsize < kNeedBytes)
        return "Not enough free disk space: the game files need about 3 GB in " + user + ".";
    std::string part = user + "/game.partial", dest = user + "/game";
    removeTree(part);
    fprintf(stderr, "fe10-setup: extracting %s -> %s\n", image.c_str(), dest.c_str());
    {
        std::unique_ptr<Notice> note;
        if (ui)
            note.reset(new Notice("Radiant Dawn: first start",
                                  "Extracting the game files from your disc (about 3 GB).\n"
                                  "This takes a minute or two; the game starts by itself when it is done."));
        rc = run({dtk, "disc", "extract", "-q", image, part}, nullptr);
    }
    if (rc != 0) {
        removeTree(part);
        return "Extracting the disc failed (dtk exit code " + std::to_string(rc) + ").";
    }
    std::string err = checkTree(part, true);
    if (!err.empty()) {
        removeTree(part);
        return err;
    }
    removeTree(dest);
    if (rename(part.c_str(), dest.c_str()) != 0) return "Could not move the extracted files to " + dest + ".";
    return "";
}

void remember(const std::string& root, const std::string& source) {
    fe10_setting_set("game.root", root.c_str());
    fe10_setting_set("game.source", source.c_str());
    fe10_settings_save();
}
}  // namespace

/* host_main.cpp appBundleSetup: the files/ folder to run from. Exits when the player cancels
   or (non-interactive) when the given disc does not work. */
extern "C" const char* fe10_game_setup(const char* userDir, const char* exeDir) {
    static std::string files;
    std::string user = userDir, dtk = findDtk(exeDir);
    /* 1. the remembered tree, 2. a tree extracted earlier into the user folder */
    std::string root = fe10_setting("game.root", "");
    const char* disc = getenv("FE10_DISC");
    if (!disc || !*disc) {
        for (const std::string& r : {root, user + "/game"}) {
            if (!r.empty() && checkTree(r, false).empty()) {
                if (r != root) remember(r, fe10_setting("game.source", ""));
                files = r + "/files";
                return files.c_str();
            }
        }
    }
    bool ui = (!disc || !*disc) && !automated();
    if (!ui && (!disc || !*disc)) {
        fprintf(stderr, "fe10-setup: no game files configured; set FE10_DISC=<RFEE01 disc image or extracted folder> "
                        "or start the app normally to choose them\n");
        exit(1);
    }
    std::string msg =
        "Radiant Dawn needs your own copy of Fire Emblem: Radiant Dawn for the Wii "
        "(US version, game ID RFEE01, revision 1). No game data comes with this app.\n\n"
        "Choose a disc image (.wbfs, .iso, .rvz, ...) made from your disc, or a folder with "
        "the extracted disc (files and sys). A disc image is extracted once to\n" + user + "/game.";
    for (;;) {
        std::string src;
        bool folder = false;
        if (ui) {
            int b = alert("Welcome to Radiant Dawn", msg, "Choose Disc Image…", "Quit", "Choose Extracted Folder…");
            if (b == 1 || b < 0) exit(0);
            folder = b == 2;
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
            err = extractImage(src, user, dtk, ui);
            if (err.empty()) {
                remember(user + "/game", src);
                files = user + "/game/files";
                return files.c_str();
            }
        }
        fprintf(stderr, "fe10-setup: %s: %s\n", src.c_str(), err.c_str());
        if (!ui) exit(1);
        if (alert("This copy cannot be used", err, "Choose Again", "Quit", nullptr, true) != 0) exit(0);
    }
}
#endif
