/* GameCube memory card in slot A, holding the player's Path of Radiance save (docs/port/POR_TRANSFER.md).

   When a new game starts, the Wii game looks for Path of Radiance's save file on a GameCube memory
   card in slot A (game GFEE, maker 01, file FIREEMBLEM8J, 19 blocks) and offers to carry its clear
   data over. It reads the card through the SDK's CARD functions (rJ_800799AC: probe, mount, check,
   find the file by CARDGetStatus, CARDFastOpen, one CARDReadAsync of 0x26000 bytes, close,
   unmount); the rest (the questions, the checks, the transfer) is the game's own code.

   Here the card is a read-only card that holds one file: the save the player imported on the mod
   menu's Saves page, kept as <user dir>/por_save/01-GFEE-FIREEMBLEM8J.gci (Dolphin's GCI format: the
   64-byte directory entry, then the blocks). When there is none, or it has no clear data, the card is the
   Path of Radiance port's own save on this computer, if that has clear data (only read, never copied or
   written), also when a game launcher keeps it; "Remove Save" switches this off (por_save/off) until the next import or "Offer Found Save".
   Without either there is no card (CARD_RESULT_NOCARD). Asynchronous calls complete before they return; their callback runs
   synchronously (as in nand_host.cpp).

   Import sources: a .gci file (Dolphin's Memory Card Manager export, Dolphin's GCI folder, or the
   Path of Radiance port's card folder), a raw memory card image (Dolphin's MemoryCardA.USA.raw), a
   .gcs (GameShark) file, or a folder holding one of these.

   FE10_POR_SAVE=path   use this file/card/folder as the card's source instead of the imported save
                        ("off": no card; "auto": the Path of Radiance port's save also in automated
                        runs, which otherwise never look for it, so that they are the same everywhere)
   FE10_TRACE_CARD=1    print every CARD call */
#include "fe10/replacefile.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

extern "C" const char* fe10_user_dir(void);   /* settings.cpp */

namespace {
namespace fs = std::filesystem;

enum {
    CARD_READY = 0, CARD_BUSY = -1, CARD_NOCARD = -3, CARD_NOFILE = -4, CARD_IOERROR = -5,
    CARD_NOPERM = -10, CARD_LIMIT = -11, CARD_FATAL = -128,
};
constexpr uint32_t kBlock = 0x2000;
constexpr const char* kName = "FIREEMBLEM8J";
constexpr uint32_t kBlocks = 19;   /* 0x26000 bytes: the size the game reads */

typedef void (*CardCb)(int32_t chan, int32_t result);

/* CARDFileInfo (SDK, 0x14 bytes, in game memory, host order) */
struct FileInfo {
    int32_t chan, fileNo, offset, length;
    uint16_t iBlock, pad;
};
/* CARDStat (SDK, 0x6C bytes, host order) */
struct Stat {
    char fileName[32];
    uint32_t length, time;
    char gameName[4];
    char company[2];
    uint8_t bannerFormat, pad;
    uint32_t iconAddr;
    uint16_t iconFormat, iconSpeed;
    uint32_t commentAddr;
    uint32_t offsetBanner, offsetBannerTlut, offsetIcon[8], offsetIconTlut, offsetData;
};
static_assert(sizeof(FileInfo) == 0x14 && sizeof(Stat) == 0x6C, "CARD struct sizes");

uint16_t be16(const uint8_t* p) { return (uint16_t)(p[0] << 8 | p[1]); }
uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

bool trace() {
    static int t = -1;
    if (t < 0) t = getenv("FE10_TRACE_CARD") && *getenv("FE10_TRACE_CARD") == '1';
    return t;
}

bool readAll(const std::string& p, std::vector<uint8_t>& out, size_t max = 64u << 20) {
    FILE* f = fe10::openFile(p, "rb");
    if (!f) return false;
    out.clear();
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        out.insert(out.end(), buf, buf + n);
        if (out.size() > max) break;
    }
    fclose(f);
    return out.size() <= max;
}

/* directory entry of Path of Radiance's save? */
bool isPorEntry(const uint8_t* d) {
    return memcmp(d, "GFEE", 4) == 0 && memcmp(d + 4, "01", 2) == 0 && strncmp((const char*)d + 8, kName, 32) == 0;
}
bool gciOk(const std::vector<uint8_t>& g) {
    return g.size() == 0x40 + (size_t)kBlocks * kBlock && isPorEntry(g.data()) && be16(g.data() + 0x38) == kBlocks;
}

/* a raw memory card image: the PoR file as a .gci ("" = found) */
std::string fromRaw(const std::vector<uint8_t>& c, std::vector<uint8_t>& gci) {
    size_t nb = c.size() / kBlock;
    if (c.size() % kBlock || nb < 5 + kBlocks) return "not a memory card image";
    /* directory: block 1 or 2 (the one with the higher update counter), BAT: block 3 or 4 */
    auto pick = [&](size_t a, size_t b, size_t ctrOff) {
        int16_t ca = (int16_t)be16(&c[a * kBlock + ctrOff]), cb = (int16_t)be16(&c[b * kBlock + ctrOff]);
        return (int16_t)(cb - ca) > 0 ? b : a;
    };
    size_t dir = pick(1, 2, 0x1FFA), bat = pick(3, 4, 4);
    for (int i = 0; i < 127; i++) {
        const uint8_t* e = &c[dir * kBlock + i * 0x40];
        if (!isPorEntry(e)) continue;
        uint16_t first = be16(e + 0x36), len = be16(e + 0x38);
        if (len != kBlocks) return "the Path of Radiance file on this card has an unexpected size";
        gci.assign(e, e + 0x40);
        uint16_t b = first;
        for (uint16_t k = 0; k < len; k++) {
            if (b < 5 || b >= nb) return "the memory card image is damaged (block chain)";
            const uint8_t* blk = &c[b * kBlock];
            gci.insert(gci.end(), blk, blk + kBlock);
            uint16_t next = be16(&c[bat * kBlock + 0xA + (b - 5) * 2]);
            b = next;
        }
        return "";
    }
    return "no Path of Radiance save on this memory card";
}

/* clear data in the save, counted as the game does: of the six chapter slots (0x2000 + i * 0x4000 of
   the file data, FE8J header) the newest one per save number (+0x62, time +0x48) counts when its kind
   +0x64 is 0x20 "cleared" (rP fn_801062C0, rF fn_801959A0 state 0x14) */
int clearCount(const std::vector<uint8_t>& gci) {
    int best[256];
    uint32_t tm[256] = {};
    for (int& x : best) x = -1;
    for (int i = 0; i < 6; i++) {
        size_t o = 0x40 + 0x2000 + (size_t)i * 0x4000;
        if (o + 0x70 > gci.size()) break;
        const uint8_t* h = gci.data() + o;
        if (be32(h + 0x40) != 0x4645384A || be32(h + 0x44) != 0x20050201 || h[0x60] == 1) continue;
        uint32_t t = be32(h + 0x48);
        if (t > 0x100000) t = 0;
        if (best[h[0x62]] < 0 || tm[h[0x62]] < t) best[h[0x62]] = i, tm[h[0x62]] = t;
    }
    int n = 0;
    for (int k = 0; k < 5; k++)
        if (best[k] >= 0 && gci[0x40 + 0x2000 + (size_t)best[k] * 0x4000 + 0x64] == 0x20) n++;
    return n;
}

/* the files in a folder that may hold a save, sorted. On Windows without the names that are not plain
   ASCII: path::string() ends the program for one that the code page does not have */
std::vector<std::string> saveFiles(const std::string& dir) {
    std::vector<std::string> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path name = it->path().filename();
#ifdef _WIN32
        if (std::any_of(name.native().begin(), name.native().end(), [](wchar_t c) { return c > 126; })) continue;
#endif
        std::string ext = name.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".gci" || ext == ".raw" || ext == ".gcp" || ext == ".gcs") out.push_back(dir + "/" + name.string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

/* any supported file or folder -> the save as .gci bytes; returns "" or the reason. Of a
   folder's saves the first one with clear data, else the first one */
std::string loadSource(const std::string& path, std::vector<uint8_t>& gci, std::string* what) {
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
        std::vector<std::string> files = saveFiles(path);
        bool found = false;
        for (const std::string& f : files) {
            std::vector<uint8_t> g;
            std::string w;
            if (fs::is_directory(f, ec) || !loadSource(f, g, &w).empty()) continue;
            const bool clear = clearCount(g) > 0;
            if (!found || clear) {
                gci = std::move(g);
                if (what) *what = w;
            }
            found = true;
            if (clear) break;
        }
        if (found) return "";
        return "no Path of Radiance save in this folder";
    }
    std::vector<uint8_t> d;
    if (!readAll(path, d)) return "cannot read the file";
    if (gciOk(d)) {
        gci = d;
        if (what) *what = "GCI save";
        return "";
    }
    /* GameShark .gcs: 0x110-byte header, then the GCI */
    if (d.size() == 0x110 + 0x40 + (size_t)kBlocks * kBlock) {
        std::vector<uint8_t> g(d.begin() + 0x110, d.end());
        if (gciOk(g)) {
            gci = g;
            if (what) *what = "GameShark save";
            return "";
        }
    }
    if (d.size() >= 0x40 && memcmp(d.data(), "GFEE", 4) == 0 && !gciOk(d)) {
        if (isPorEntry(d.data())) return "this Path of Radiance save file is incomplete or damaged";
        return "this is another Path of Radiance file, not the save (FIREEMBLEM8J)";
    }
    if (d.size() >= 0x40 && d.size() % kBlock == 0 && d.size() >= 0x80000) {
        std::string e = fromRaw(d, gci);
        if (e.empty() && what) *what = "memory card image";
        return e;
    }
    return "not a Path of Radiance save (expected a .gci file or a GameCube memory card image)";
}

/* beside the saves (nand/), which stay in the user folder also in Linux portable mode */
std::string storeDir() {
    const char* n = getenv("FE10_NAND_DIR");
    if (n && *n) {
        std::string d = n;
        while (d.size() > 1 && (d.back() == '/' || d.back() == '\\')) d.pop_back();
        size_t sl = d.find_last_of("/\\");
        if (sl != std::string::npos) return d.substr(0, sl) + "/por_save";
    }
    return std::string(fe10_user_dir()) + "/por_save";
}
std::string storePath() { return storeDir() + "/01-GFEE-FIREEMBLEM8J.gci"; }
std::string offPath() { return storeDir() + "/off"; }   /* there: the port's save is not offered */
bool exists(const std::string& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

/* as fe10_setup_automated (setupui.cpp, only in the build with graphics) */
bool automated() {
    for (const char* v : {"FE10_BOT", "FE10_OFFSCREEN", "FE10_FAST", "FE10_HEADLESS", "FE10_AUTOPRESS", "FE10_QUIT_FRAME",
                          "FE10_INPUT_SIM", "FE10_SHOT", "FE10_DISC"})
        if (const char* e = getenv(v); e && *e) return true;
    return false;
}

#if defined(__APPLE__)
constexpr const char* kUsual[] = {"FE9Port", "Fire Emblem Path of Radiance"};
#else
constexpr const char* kUsual[] = {"Path of Radiance", "FE9Port"};
#endif
/* the folder the programs of this user keep their data in, "" = none */
std::string dataHome() {
#if defined(_WIN32)
    const char* a = getenv("APPDATA");
    return a ? a : "";
#else
    const char* h = getenv("HOME");
    const std::string home = h ? h : "";
#if defined(__linux__)
    const char* x = getenv("XDG_DATA_HOME");
    return x && *x == '/' ? std::string(x) : home + "/.local/share";
#else
    return home + "/Library/Application Support";
#endif
#endif
}

/* ---- saves of a Path of Radiance port that a game launcher started (docs/port/POR_TRANSFER.md)

   Launchers give each game a folder of its own, <game folder>/recompdata, and the port's memory card is card_a
   in it. Looked for, only reading, in the game folders beside our own (when a launcher started us too), in the
   libraries of RecompLauncher and Quiver, and in the game folders their lists name. What the game folder is
   called does not matter. On a thread of its own: a library may be on a slow drive. */
constexpr const char* kData = "recompdata";

/* can p be turned into a string? (Windows: path::string() ends the program for what the code page lacks) */
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned __stdcall GetACP(void);
#endif
bool named(const fs::path& p) {
#ifdef _WIN32
    static const bool u8 = GetACP() == 65001;   /* as the manifest asks for */
    for (wchar_t c : p.native())
        if (u8 ? c >= 0xD800 && c < 0xE000 : c > 126) return false;
#endif
    (void)p;
    return true;
}
bool utf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = (uint8_t)s[i++];
        int n = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if (n < 0) return false;
        for (; n; n--)
            if (i >= s.size() || ((uint8_t)s[i++] & 0xC0) != 0x80) return false;
    }
    return true;
}

/* the JSON string that starts at s[i] == '"'; i ends up behind it */
std::string jsonString(const std::string& s, size_t& i) {
    std::string o;
    auto hex = [&](size_t at) {
        unsigned v = 0;
        for (size_t k = at; k < at + 4; k++) {
            const char c = k < s.size() ? s[k] : 0;
            v = v << 4 | (unsigned)(c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0);
        }
        return v;
    };
    for (i++; i < s.size() && s[i] != '"'; i++) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            o += s[i];
            continue;
        }
        const char c = s[++i];
        if (c != 'u') {
            o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
            continue;
        }
        unsigned v = hex(i + 1);
        i += 4;
        if (v >= 0xD800 && v < 0xDC00 && i + 2 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u') {
            v = 0x10000 + ((v - 0xD800) << 10) + ((hex(i + 3) - 0xDC00) & 0x3FF);
            i += 6;
        }
        if (v < 0x80) o += (char)v;
        else if (v < 0x800) o += {(char)(0xC0 | v >> 6), (char)(0x80 | (v & 63))};
        else if (v < 0x10000) o += {(char)(0xE0 | v >> 12), (char)(0x80 | (v >> 6 & 63)), (char)(0x80 | (v & 63))};
        else o += {(char)(0xF0 | v >> 18), (char)(0x80 | (v >> 12 & 63)), (char)(0x80 | (v >> 6 & 63)), (char)(0x80 | (v & 63))};
    }
    i++;
    return o;
}
/* absolute paths that a JSON file has under this key, as "key": "path" or "key": ["path", ...], at any depth */
void jsonPaths(const std::string& s, const char* key, std::vector<std::string>& out) {
    auto space = [&](size_t& i) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
    };
    auto add = [&](const std::string& p) {
        if (!p.empty() && p.find('\0') == std::string::npos && utf8(p) && fs::path(p).is_absolute()) out.push_back(p);
    };
    for (size_t i = 0; i < s.size();) {
        if (s[i] != '"') {
            i++;
            continue;
        }
        if (jsonString(s, i) != key) continue;
        space(i);
        if (i >= s.size() || s[i] != ':') continue;
        space(++i);
        const bool list = i < s.size() && s[i] == '[';
        if (list) space(++i);
        while (i < s.size() && s[i] == '"') {
            add(jsonString(s, i));
            space(i);
            if (!list || i >= s.size() || s[i] != ',') break;
            space(++i);
        }
    }
}
std::string readText(const std::string& file) {
    std::vector<uint8_t> d;
    std::error_code ec;
    if (!fs::is_regular_file(file, ec) || !readAll(file, d, 32u << 20)) return "";
    return std::string(d.begin(), d.end());
}

struct Places {   /* from the environment, which a thread must not read */
    std::string own;                  /* RECOMPLAUNCHER_DATA */
    std::vector<std::string> homes;   /* data folders of this user's programs */
    std::string library;              /* RecompLauncher's usual library */
};
Places launcherPlaces() {
    Places p;
    if (const char* d = getenv("RECOMPLAUNCHER_DATA")) p.own = d;
    while (p.own.size() > 1 && (p.own.back() == '/' || p.own.back() == '\\')) p.own.pop_back();
    if (std::string h = dataHome(); !h.empty()) p.homes.push_back(h);
#if defined(_WIN32)
    const char* drive = getenv("SystemDrive");
    p.library = std::string(drive && *drive ? drive : "C:") + "\\Recomp Library";
#else
    const char* h = getenv("HOME");
    if (!h || !*h) return p;
    p.library = std::string(h) + "/Games/Recomp Library";
#if defined(__linux__)
    /* inside a Flatpak XDG_DATA_HOME is the Flatpak's own; RecompLauncher's Flatpak keeps its list there,
       Quiver's uses ~/.local/share */
    p.homes.push_back(std::string(h) + "/.local/share");
    p.homes.push_back(std::string(h) + "/.var/app/com.recomplauncher.RecompLauncher/data");
#endif
#endif
    return p;
}

std::vector<std::string> launcherDirs(const Places& p) {
    std::vector<std::string> roots, games, out;
    auto once = [](std::vector<std::string>& v, const std::string& x) {
        if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x);
    };
    if (utf8(p.own))
        if (const fs::path own(p.own); own.is_absolute() && own.filename() == kData)
            once(roots, own.parent_path().parent_path().string());
    once(roots, p.library);
    for (const std::string& h : p.homes) {
        const std::string rl = readText(h + "/com.recomplauncher.app/library.json"), quiver = h + "/com.quiverlauncher.app";
        for (const char* key : {"library_dir", "library_dirs"}) jsonPaths(rl, key, roots);
        jsonPaths(rl, "path", games);
        once(roots, quiver + "/apps");
        jsonPaths(readText(quiver + "/apps-folder.json"), "path", roots);
        jsonPaths(readText(quiver + "/installs.json"), "dir", games);
    }
    int budget = 5000;   /* folder entries: never a whole drive, whatever a list names */
    std::error_code ec;
    auto game = [&](const fs::path& g) {   /* a game folder that a launcher gave its data folder */
        if (!fs::is_directory(g / kData, ec)) return false;
        if (fs::is_directory(g / kData / "card_a", ec)) once(out, (g / kData / "card_a").string());
        return true;
    };
    auto inside = [&](const std::string& root, std::vector<std::string>* rest) {
        for (fs::directory_iterator it(root, ec), end; !ec && it != end && budget > 0; it.increment(ec), budget--) {
            std::error_code e2;
            const fs::path& g = it->path();
            if (!named(g) || !it->is_directory(e2) || g.filename().string()[0] == '.') continue;
            if (!game(g) && rest) rest->push_back(g.string());
        }
    };
    for (const std::string& g : games)
        if (budget-- > 0) game(g);
    std::vector<std::string> seen, groups;
    for (const std::string& r : roots) {
        if (std::find(seen.begin(), seen.end(), r) != seen.end()) continue;
        seen.push_back(r);
        inside(r, &groups);
    }
    for (const std::string& g : groups) inside(g, nullptr);   /* Quiver sorts games into folders, one per console */
    return out;
}

/* never destroyed: the thread may still run when the game ends */
struct Search {
    std::mutex mu;
    std::condition_variable cv;
    std::vector<std::string> dirs;
    std::chrono::steady_clock::time_point at;
    bool running = false, done = false;
};
Search& search() {
    static Search* s = new Search;
    return *s;
}
bool automatic() {   /* may the port's save be looked for? */
    const char* e = getenv("FE10_POR_SAVE");
    return (e && strcmp(e, "auto") == 0) || (!(e && *e) && !automated());
}
/* what was found so far; starts a search at most every 30 seconds. wait: for the first one, up to 2 seconds */
std::vector<std::string> launched(bool wait) {
    if (!automatic()) return {};
    Search& s = search();
    std::unique_lock lk{s.mu};
    if (!s.running && (!s.done || std::chrono::steady_clock::now() - s.at > std::chrono::seconds(30))) {
        s.running = true;
        std::thread([&s, p = launcherPlaces()] {
            std::vector<std::string> d = launcherDirs(p);
            std::lock_guard l2{s.mu};
            if (trace())
                for (const std::string& x : d) fprintf(stderr, "fe10-card: from a launcher: %s\n", x.c_str());
            s.dirs = std::move(d);
            s.at = std::chrono::steady_clock::now();
            s.running = false;
            s.done = true;
            s.cv.notify_all();
        }).detach();
    }
    if (wait && !s.done) s.cv.wait_for(lk, std::chrono::seconds(2), [&] { return s.done; });
    return s.dirs;
}

/* the folders the Path of Radiance port may keep its memory card in: its usual one (its fe9_save_dir), the
   names that had before, then those of game launchers */
std::vector<std::string> portDirs(bool wait = false) {
    std::vector<std::string> out;
    const std::string home = dataHome();
    if (!home.empty())
        for (const char* n : kUsual) out.push_back((fs::path(home) / n / "card_a").make_preferred().string());
    for (const std::string& d : launched(wait)) out.push_back(d);
    return out;
}

/* of these folders the one with the clear data saved last ("" = none). The game asks for the card in every frame of the
   file menu: the folders are looked at every 2 seconds, the saves read only when something changed */
std::string autoSource(bool now = false) {
    static std::mutex mu;
    static std::string found, seen;
    static std::chrono::steady_clock::time_point at;
    static bool have = false;
    std::lock_guard lk{mu};
    if (!automatic()) return "";
    const auto t = std::chrono::steady_clock::now();
    if (have && !now && t - at < std::chrono::seconds(2)) return found;
    at = t;
    const std::vector<std::string> dirs = portDirs(now);
    std::string state = "|";
    for (const std::string& d : dirs)
        for (const std::string& f : saveFiles(d)) {
            std::error_code e1, e2;
            state += f + "|" + std::to_string(fs::file_size(f, e1)) + "|" +
                     std::to_string((long long)fs::last_write_time(f, e2).time_since_epoch().count()) + "|";
        }
    if (have && state == seen) return found;
    seen = state;
    have = true;
    found.clear();
    uint32_t last = 0;
    for (const std::string& d : dirs) {
        std::vector<uint8_t> g;
        std::error_code ec;
        if (!fs::is_directory(d, ec) || !loadSource(d, g, nullptr).empty() || !clearCount(g)) continue;
        const uint32_t saved = be32(g.data() + 0x28);   /* the card's time of the last write */
        if (!found.empty() && saved <= last) continue;
        found = d;
        last = saved;
    }
    return found;
}
/* the imported save has clear data? (read again only when it changed) */
int storeState() {   /* 0 = none, 1 = clear data, 2 = without */
    static std::mutex mu;
    static int state = 0;
    static uintmax_t size = 0;
    static fs::file_time_type time;
    std::lock_guard lk{mu};
    std::error_code ec, e2;
    const uintmax_t n = fs::file_size(storePath(), ec);
    const auto t = fs::last_write_time(storePath(), e2);
    if (ec || e2) return state = 0;
    if (state && n == size && t == time) return state;
    size = n, time = t;
    std::vector<uint8_t> g;
    return state = loadSource(storePath(), g, nullptr).empty() && clearCount(g) > 0 ? 1 : 2;
}

/* the card */
struct Card {
    std::mutex mu;
    bool mounted = false;
    int32_t result = CARD_NOCARD;
    std::vector<uint8_t> gci;   /* the file while mounted */
} gCard;

/* what the card holds: FE10_POR_SAVE, the imported save, the Path of Radiance port's save; "" = no card */
std::string sourcePath(bool now = false) {
    if (const char* e = getenv("FE10_POR_SAVE"); e && *e && strcmp(e, "auto") != 0)
        return strcmp(e, "off") == 0 || !exists(e) ? std::string() : std::string(e);
    const int st = storeState();
    if (st != 1 && !exists(offPath()))
        if (std::string a = autoSource(now); !a.empty()) return a;
    return st ? storePath() : std::string();
}
bool present() { return !sourcePath().empty(); }

/* date and time of the save's card comment */
std::string savedAt(const std::vector<uint8_t>& g) {
    const uint32_t c = be32(g.data() + 0x3C);
    if (c > g.size() - 0x40 - 64) return "";
    const char* p = (const char*)g.data() + 0x40 + c + 32;
    std::string s(p, strnlen(p, 32));
    while (!s.empty() && s.back() == ' ') s.pop_back();
    size_t n;
    while ((n = s.find("  ")) != std::string::npos) s.erase(n, 1);
    return s;
}

void done(CardCb cb, int32_t chan, int32_t r) {
    gCard.result = r;
    if (cb) cb(chan, r);
}
} // namespace

extern "C" {

void fe10_CARDInit(void) {}

/* at the start of the game, so that the search is over when a menu asks for the card */
void fe10_por_search(void) { launched(false); }

int32_t fe10_CARDProbeEx(int32_t chan, int32_t* memSize, int32_t* sectorSize) {
    bool on = chan == 0 && present();
    if (memSize) *memSize = on ? 16 : 0;   /* Mbit: a 251-block card */
    if (sectorSize) *sectorSize = on ? (int32_t)kBlock : 0;
    return on ? CARD_READY : CARD_NOCARD;
}

int32_t fe10_CARDGetResultCode(int32_t chan) { return chan == 0 ? gCard.result : CARD_NOCARD; }

int32_t fe10_CARDMountAsync(int32_t chan, void*, CardCb detachCb, CardCb attachCb) {
    (void)detachCb;   /* never pulled */
    std::lock_guard lk{gCard.mu};
    const std::string src = chan == 0 ? sourcePath(true) : std::string();
    if (src.empty()) {
        gCard.result = CARD_NOCARD;
        return CARD_NOCARD;
    }
    std::string err = loadSource(src, gCard.gci, nullptr);
    if (!err.empty()) {
        /* a card with nothing the game knows on it */
        fprintf(stderr, "fe10-card: %s: %s\n", src.c_str(), err.c_str());
        gCard.gci.clear();
    }
    gCard.mounted = true;
    if (trace()) fprintf(stderr, "fe10-card: mount (%s: %s)\n", gCard.gci.empty() ? "empty" : "Path of Radiance save", src.c_str());
    gCard.result = CARD_BUSY;
    done(attachCb, chan, CARD_READY);
    return CARD_READY;
}

int32_t fe10_CARDCheckAsync(int32_t chan, CardCb cb) {
    std::lock_guard lk{gCard.mu};
    if (chan != 0 || !gCard.mounted) return gCard.result = CARD_NOCARD;
    gCard.result = CARD_BUSY;
    done(cb, chan, CARD_READY);
    return CARD_READY;
}

int32_t fe10_CARDUnmount(int32_t chan) {
    std::lock_guard lk{gCard.mu};
    if (chan != 0) return CARD_NOCARD;
    gCard.mounted = false;
    gCard.gci.clear();
    gCard.result = CARD_NOCARD;
    if (trace()) fprintf(stderr, "fe10-card: unmount\n");
    return CARD_READY;
}

int32_t fe10_CARDGetStatus(int32_t chan, int32_t fileNo, void* out) {
    std::lock_guard lk{gCard.mu};
    if (chan != 0 || !gCard.mounted) return gCard.result = CARD_NOCARD;
    if (fileNo < 0 || fileNo >= 127) return gCard.result = CARD_FATAL;
    if (fileNo != 0 || gCard.gci.empty()) return gCard.result = CARD_NOFILE;
    const uint8_t* e = gCard.gci.data();
    Stat s{};
    memcpy(s.fileName, e + 8, 32);
    s.length = be16(e + 0x38) * kBlock;
    s.time = be32(e + 0x28);
    memcpy(s.gameName, e, 4);
    memcpy(s.company, e + 4, 2);
    s.bannerFormat = e[7];
    s.iconAddr = be32(e + 0x2C);
    s.iconFormat = be16(e + 0x30);
    s.iconSpeed = be16(e + 0x32);
    s.commentAddr = be32(e + 0x3C);
    /* offsets as the SDK computes them (UpdateIconOffsets); the game does not use them */
    uint32_t off = s.iconAddr;
    s.offsetBanner = (s.bannerFormat & 3) ? off : 0xFFFFFFFF;
    off += (s.bannerFormat & 3) == 1 ? 96 * 32 + 512 : (s.bannerFormat & 3) == 2 ? 96 * 32 * 2 : 0;
    s.offsetBannerTlut = (s.bannerFormat & 3) == 1 ? off - 512 : 0xFFFFFFFF;
    bool tlut = false;
    for (int i = 0; i < 8; i++) {
        int f = (s.iconFormat >> (i * 2)) & 3;
        s.offsetIcon[i] = f ? off : 0xFFFFFFFF;
        off += f == 1 ? 32 * 32 : f == 2 ? 32 * 32 * 2 : 0;
        tlut |= f == 1;
    }
    s.offsetIconTlut = tlut ? off : 0xFFFFFFFF;
    s.offsetData = off + (tlut ? 512 : 0);
    memcpy(out, &s, sizeof s);
    if (trace()) fprintf(stderr, "fe10-card: status %d: %.32s\n", fileNo, s.fileName);
    return gCard.result = CARD_READY;
}

int32_t fe10_CARDFastOpen(int32_t chan, int32_t fileNo, void* info) {
    std::lock_guard lk{gCard.mu};
    if (chan != 0 || !gCard.mounted) return gCard.result = CARD_NOCARD;
    if (fileNo != 0 || gCard.gci.empty()) return gCard.result = CARD_NOFILE;
    FileInfo fi{};
    fi.chan = chan;
    fi.fileNo = fileNo;
    fi.offset = 0;
    fi.length = (int32_t)(gCard.gci.size() - 0x40);
    fi.iBlock = 5;
    memcpy(info, &fi, sizeof fi);
    if (trace()) fprintf(stderr, "fe10-card: open %d\n", fileNo);
    return gCard.result = CARD_READY;
}

int32_t fe10_CARDClose(void* info) {
    FileInfo fi;
    memcpy(&fi, info, sizeof fi);
    fi.chan = -1;
    memcpy(info, &fi, sizeof fi);
    return CARD_READY;
}

int32_t fe10_CARDReadAsync(void* info, void* buf, int32_t length, int32_t offset, CardCb cb) {
    std::lock_guard lk{gCard.mu};
    FileInfo fi;
    memcpy(&fi, info, sizeof fi);
    if (fi.chan != 0 || !gCard.mounted) return gCard.result = CARD_NOCARD;
    if (gCard.gci.empty()) return gCard.result = CARD_NOFILE;
    if (length <= 0 || offset < 0 || (offset & 511) || (length & 511)) return gCard.result = CARD_FATAL;
    if ((size_t)offset + length > gCard.gci.size() - 0x40) return gCard.result = CARD_LIMIT;
    memcpy(buf, gCard.gci.data() + 0x40 + offset, length);
    fi.offset = offset + length;
    memcpy(info, &fi, sizeof fi);
    if (trace()) fprintf(stderr, "fe10-card: read 0x%X at 0x%X\n", length, offset);
    gCard.result = CARD_BUSY;
    done(cb, 0, CARD_READY);
    return CARD_READY;
}

/* the console's serial number is only known after a mount; the game uses it (called once, before
   any mount) as part of a random seed: no card, as before */
int32_t fe10_CARDGetSerialNo(int32_t, uint64_t*) { return CARD_NOCARD; }

/* ---- Saves page (savetransfer.cpp) */

/* import a Path of Radiance save from a file or folder (0 = not imported, 1 = imported, 2 = imported
   but without clear data); msg gets the result or the reason */
int fe10_por_import(const char* src, char* msg, int size) {
    std::vector<uint8_t> gci;
    std::string what;
    std::string err = loadSource(src, gci, &what);
    if (!err.empty()) {
        snprintf(msg, size, "%s", err.c_str());
        return 0;
    }
    std::error_code ec;
    fs::create_directories(storeDir(), ec);
    std::string tmp = storePath() + ".tmp";
    FILE* f = fe10::openFile(tmp, "wb");
    bool ok = f && fwrite(gci.data(), 1, gci.size(), f) == gci.size();
    if (f && fclose(f) != 0) ok = false;
    /* over an earlier import too (rename() would fail there on Windows) */
    if (!ok || fe10::replaceFile(tmp, storePath())) {
        fe10::removeFile(tmp);
        snprintf(msg, size, "cannot write %s", storePath().c_str());
        return 0;
    }
    fe10::removeFile(offPath());
    snprintf(msg, size, "%s, %d clear data", what.c_str(), clearCount(gci));
    return clearCount(gci) > 0 ? 1 : 2;
}

/* 0 = no save imported, 1 = imported with clear data, 2 = imported without clear data;
   text = the date and time of its card comment */
int fe10_por_info(char* text, int size) {
    std::vector<uint8_t> g;
    if (!readAll(storePath(), g, 1u << 20) || !gciOk(g)) {
        if (size > 0) *text = 0;
        return 0;
    }
    snprintf(text, size, "%s", savedAt(g).c_str());
    return clearCount(g) > 0 ? 1 : 2;
}

/* 1 when path holds a Path of Radiance save that can be imported */
int fe10_por_probe(const char* path) {
    std::vector<uint8_t> g;
    return loadSource(path, g, nullptr).empty() ? 1 : 0;
}

/* the i-th folder the Path of Radiance port's save may be in; 0 = no more */
int fe10_por_port_dir(int i, char* out, int size) {
    const std::vector<std::string> d = portDirs();
    if (i < 0 || (size_t)i >= d.size()) return 0;
    snprintf(out, size, "%s", d[i].c_str());
    return 1;
}

/* the Path of Radiance port's finished save: 0 = none found or an imported one with clear data is used,
   1 = a new game offers it, 2 = switched off; text = as fe10_por_info */
int fe10_por_auto(char* text, int size) {
    if (size > 0) *text = 0;
    if (storeState() == 1) return 0;
    const std::string d = autoSource();
    std::vector<uint8_t> g;
    if (d.empty() || !loadSource(d, g, nullptr).empty()) return 0;
    snprintf(text, size, "%s", savedAt(g).c_str());
    return exists(offPath()) ? 2 : 1;
}

/* offer the Path of Radiance port's save again, or no longer; 0 = could not be written */
int fe10_por_auto_set(int on) {
    if (on) return !fe10::removeFile(offPath());
    std::error_code ec;
    fs::create_directories(storeDir(), ec);
    FILE* f = fe10::openFile(offPath(), "wb");
    return f && fclose(f) == 0;
}

/* new games start without Path of Radiance data; 1 = an imported save is gone */
int fe10_por_remove(void) {
    bool gone = false;
    fe10::fileStep([&](std::error_code& ec) { gone = fs::remove(storePath(), ec); });
    fe10_por_auto_set(0);
    return gone ? 1 : 0;
}

const char* fe10_por_store_dir(void) {
    static std::string d;
    d = storeDir();
    return d.c_str();
}

} // extern "C"
