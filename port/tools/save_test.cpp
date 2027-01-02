/* save_test.cpp: standalone check of the save files' host layer (rvl-extra/nand_host.cpp and
 * card_host.cpp) without the game or its data.
 *
 *   clang++ -std=c++20 -O1 -Iport/include port/tools/save_test.cpp port/rvl-extra/nand_host.cpp \
 *       port/rvl-extra/card_host.cpp -o save_test
 *       (add -static on Windows, -framework CoreFoundation on macOS, -lSDL3 on Linux)
 *   save_test WORK                                       WORK: a scratch folder, emptied
 *   save_test WORK LAYOUT                                part 4 instead of 3, for each LAYOUT of: default library_dir
 *                                                        library_dirs game quiver quiver_moved beside broken
 *
 * Part 1 saves four times the way the game does (safe open, write, safe close), reads each one back,
 * deletes and creates. Part 2 imports a made-up Path of Radiance save twice, removes it, imports again.
 * Part 3: a finished save of the Path of Radiance port is the memory card by itself, an unfinished one is
 * not, an imported one goes first, and "Remove Save" holds; the port's folder is never written.
 * Part 4: that save in the folders of game launchers.
 * An empty save file counts as missing; one that cannot be read (macOS, Linux: no permission) is busy (-3),
 * never missing, and is not deleted; a read-only one is not written, and saving works again afterwards;
 * no backup folder without the save file is left behind.
 * On Windows another "program" keeps taking the files for 0.5 s at a time meanwhile. */
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif
namespace fs = std::filesystem;

static std::string gWork;
extern "C" {
const char* fe10_user_dir(void) { return gWork.c_str(); }
void fe10_cloud_init(const char*) {}
void fe10_cloud_saved(const char*) {}
__attribute__((noreturn)) void fe10_exit_now(void) { exit(3); }   /* "Quit" in nand_host.cpp's message */
int32_t NANDCreate(const char*, uint8_t, uint8_t);
int32_t NANDDelete(const char*);
int32_t NANDSafeOpen(const char*, void*, uint8_t, void*, uint32_t);
int32_t NANDSafeClose(void*);
int32_t NANDRead(void*, void*, uint32_t);
int32_t NANDWrite(void*, const void*, uint32_t);
int fe10_nand_backup(const char*, char*, int);
int fe10_por_import(const char*, char*, int);
int fe10_por_remove(void);
int fe10_por_info(char*, int);
int fe10_por_auto(char*, int);
int fe10_por_auto_set(int);
int fe10_por_port_dir(int, char*, int);
int32_t fe10_CARDProbeEx(int32_t, int32_t*, int32_t*);
int32_t fe10_CARDMountAsync(int32_t, void*, void (*)(int32_t, int32_t), void (*)(int32_t, int32_t));
int32_t fe10_CARDReadAsync(void*, void*, int32_t, int32_t, void (*)(int32_t, int32_t));
int32_t fe10_CARDFastOpen(int32_t, int32_t, void*);
int32_t fe10_CARDUnmount(int32_t);
}
static void putEnv(const char* n, const std::string& v) {
#ifdef _WIN32
    _putenv_s(n, v.c_str());
#else
    setenv(n, v.c_str(), 1);
#endif
}
static int gFail, gPass;
#define CHECK(c) do { if (c) gPass++; else { gFail++; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* the game starts again on NAND_RESULT_BUSY (few tries: after 5 s nand_host.cpp asks the player) */
template <class F> static int32_t busyRetry(F fn) {
    int32_t r = fn();
    for (int i = 0; i < 3 && r == -3; i++) r = fn();
    return r;
}

/* holds path without sharing for 0.5 s, again and again */
struct Holder {
    std::atomic<bool> stop{false};
    std::atomic<int> held{0};
    std::thread t;
    explicit Holder(std::string path) {
#ifdef _WIN32
        t = std::thread([this, path] {
            while (!stop) {
                HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                if (h != INVALID_HANDLE_VALUE) {
                    held++;
                    Sleep(500);
                    CloseHandle(h);
                }
                Sleep(h != INVALID_HANDLE_VALUE ? 60 : 1);
            }
        });
        for (int i = 0; i < 1000 && !held; i++) Sleep(1);
#else
        (void)path;
#endif
    }
    ~Holder() {
        stop = true;
        if (t.joinable()) {
            t.join();
            CHECK(held > 0);
        }
    }
};

int main(int argc, char** argv) {
    if (argc < 2) return fprintf(stderr, "usage: save_test WORK\n"), 2;
    std::error_code ec;
    const fs::path work = fs::absolute(argv[1]);
    fs::remove_all(work, ec);
    fs::create_directories(work, ec);
    gWork = work.string();
    const std::string nand = (work / "nand").string();
#ifdef _WIN32
    _putenv_s("FE10_NAND_DIR", nand.c_str());
#else
    setenv("FE10_NAND_DIR", nand.c_str(), 1);
#endif
    const char* name = "/title/00010000/52464545/data/FE10_US.dat";
    alignas(8) uint8_t info[0x8C];
    std::vector<uint8_t> d(0x20000), r(d.size());

    CHECK(NANDCreate(name, 0, 0) == 0);
    CHECK(NANDCreate(name, 0, 0) == -6);
    {
        Holder hold(nand + name);
        for (int k = 1; k <= 4; k++) {
            memset(d.data(), k, d.size());
            CHECK(NANDSafeOpen(name, info, 2, nullptr, 0) == 0);
            CHECK(NANDWrite(info, d.data(), (uint32_t)d.size()) == (int32_t)d.size());
            CHECK(NANDSafeClose(info) == 0);
            CHECK(busyRetry([&] { return NANDSafeOpen(name, info, 1, nullptr, 0); }) == 0);
            CHECK(NANDRead(info, r.data(), (uint32_t)r.size()) == (int32_t)r.size());
            CHECK(NANDSafeClose(info) == 0);
            CHECK(r == d);
        }
        char where[512];
        CHECK(fe10_nand_backup("test", where, sizeof where) == 1 && where[0]);
        CHECK(busyRetry([&] { return NANDDelete(name); }) == 0);
    }
    CHECK(NANDDelete(name) == -12);
    int left = 0;
    for (auto& e : fs::directory_iterator((nand + name).substr(0, (nand + name).rfind('/')), ec)) (void)e, left++;
    CHECK(left == 0);

    CHECK(NANDCreate(name, 0, 0) == 0);
    CHECK(NANDSafeOpen(name, info, 1, nullptr, 0) == -12);   /* empty */
    {   /* a read-only save file is not written, and saving works again once it is writable */
        const std::string file = nand + name;
        const std::string tmp = file + ".safe.fe10tmp";
        auto save = [&](int mark) {
            memset(d.data(), mark, d.size());
            int32_t res = NANDSafeOpen(name, info, 2, nullptr, 0);
            if (res) return res;
            NANDWrite(info, d.data(), (uint32_t)d.size());
            return NANDSafeClose(info);
        };
        auto first = [&] {
            FILE* f = fopen(file.c_str(), "rb");
            int c = f ? fgetc(f) : -1;
            if (f) fclose(f);
            return c;
        };
        const fs::perms w = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
        CHECK(save(5) == 0);
#ifndef _WIN32
        if (geteuid() != 0)   /* root may write everything */
#endif
        {
            fs::permissions(file, w, fs::perm_options::remove, ec);
            CHECK(save(6) != 0);
            CHECK(!fs::exists(tmp, ec));
            CHECK(first() == 5);
            fs::permissions(file, fs::perms::owner_write, fs::perm_options::add, ec);
        }
        CHECK(save(7) == 0);
        CHECK(first() == 7);
        fs::copy_file(file, tmp, ec);   /* as an earlier version left it */
        fs::permissions(tmp, w, fs::perm_options::remove, ec);
        CHECK(save(8) == 0);
        CHECK(first() == 8);
        CHECK(!fs::exists(tmp, ec));
    }
#ifndef _WIN32
    if (geteuid() != 0) {   /* root may read everything */
        const std::string file = nand + name;
        auto backups = [&] {
            int n = 0;
            for (auto& e : fs::directory_iterator(work / "save_backups", ec)) (void)e, n++;
            return n;
        };
        CHECK(NANDSafeOpen(name, info, 2, nullptr, 0) == 0);
        CHECK(NANDWrite(info, d.data(), (uint32_t)d.size()) == (int32_t)d.size());
        CHECK(NANDSafeClose(info) == 0);
        const int before = backups();
        fs::permissions(file, fs::perms::none, ec);
        CHECK(NANDSafeOpen(name, info, 1, nullptr, 0) == -3);
        CHECK(NANDSafeOpen(name, info, 2, nullptr, 0) == -128);
        CHECK(NANDDelete(name) == -3);
        CHECK(fs::file_size(file, ec) == d.size());
        CHECK(backups() == before);
        fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write, ec);
        CHECK(NANDSafeOpen(name, info, 1, nullptr, 0) == 0);
        CHECK(NANDRead(info, r.data(), (uint32_t)r.size()) == (int32_t)r.size());
        CHECK(NANDSafeClose(info) == 0);
        CHECK(r == d);
    }
#endif
    CHECK(NANDDelete(name) == 0);

    std::vector<uint8_t> g(0x40 + 19 * 0x2000);
    memcpy(g.data(), "GFEE01", 6);
    memcpy(g.data() + 8, "FIREEMBLEM8J", 12);
    g[0x39] = 19;
    const std::string src = (work / "in.gci").string(), kept = (work / "por_save/01-GFEE-FIREEMBLEM8J.gci").string();
    char msg[512];
    auto import = [&](uint8_t mark) {
        g[0x1000] = mark;
        FILE* f = fopen(src.c_str(), "wb");
        fwrite(g.data(), 1, g.size(), f);
        fclose(f);
        int res = fe10_por_import(src.c_str(), msg, sizeof msg);
        if (!res) fprintf(stderr, "import: %s\n", msg);
        return res == 2;
    };
    auto mark = [&] {
        FILE* f = fopen(kept.c_str(), "rb");
        if (!f) return -1;
        fseek(f, 0x1000, SEEK_SET);
        int c = fgetc(f);
        fclose(f);
        return c;
    };
    CHECK(import(1));
    CHECK(mark() == 1);
    CHECK(import(2));   /* over the first one */
    CHECK(mark() == 2);
    {
        Holder hold(kept);
        CHECK(import(3));
        CHECK(fe10_por_remove() == 1);
    }
    CHECK(import(4));
    CHECK(mark() == 4);
    CHECK(!fs::exists(kept + ".tmp", ec));

    if (argc <= 2) {
        putEnv("FE10_POR_SAVE", "");
        for (const char* v : {"APPDATA", "HOME", "XDG_DATA_HOME"}) putEnv(v, (work / "profile").string());
        putEnv("SystemDrive", (work / "profile").string());
        fs::remove_all(work / "por_save", ec);
        const fs::path now = work / "profile"
#ifdef __APPLE__
            / "Library" / "Application Support" / "FE9Port" / "card_a";
#else
            / "Path of Radiance" / "card_a";
#endif
        char d0[1024], t[128];
        CHECK(fe10_por_port_dir(0, d0, sizeof d0) == 1 && fs::path(d0) == now);
        CHECK(fe10_por_port_dir(1, d0, sizeof d0) == 1);
        const fs::path old = d0;
        auto put = [&](const fs::path& dir, const char* file, bool clear, uint8_t mark, uint8_t time = 0) {
            std::vector<uint8_t> x = g;
            uint8_t* h = x.data() + 0x40 + 0x2000;
            const uint8_t magic[8] = {0x46, 0x45, 0x38, 0x4A, 0x20, 0x05, 0x02, 0x01};
            memcpy(h + 0x40, magic, 8);
            h[0x64] = clear ? 0x20 : 1;
            x[0x40] = mark;
            x[0x28] = time;
            fs::create_directories(dir);
            FILE* f = fopen((dir / file).string().c_str(), "wb");
            fwrite(x.data(), 1, x.size(), f);
            fclose(f);
        };
        /* first byte of the card's file, -1 = no card */
        auto card = [&]() -> int {
            static uint8_t buf[0x200];
            uint8_t fi[0x14];
            if (fe10_CARDMountAsync(0, nullptr, nullptr, nullptr)) return -1;
            CHECK(fe10_CARDProbeEx(0, nullptr, nullptr) == 0);
            int res = fe10_CARDFastOpen(0, 0, fi) || fe10_CARDReadAsync(fi, buf, sizeof buf, 0, nullptr) ? -2 : buf[0];
            fe10_CARDUnmount(0);
            return res;
        };
        CHECK(card() == -1);
        put(now, "a.gci", false, 10);
        CHECK(card() == -1);                       /* not finished */
        CHECK(fe10_por_auto(t, sizeof t) == 0);
        put(old, "a.gci", true, 11);
        CHECK(card() == 11);                       /* in a folder with an earlier name */
        put(now, "b.gci", true, 12);
        CHECK(card() == 12);                       /* finished meanwhile; beside an unfinished one */
        CHECK(fe10_por_auto(t, sizeof t) == 1);
        putEnv("FE10_BOT", "1");
        CHECK(card() == -1);                       /* automated runs are the same everywhere */
        putEnv("FE10_POR_SAVE", "auto");
        CHECK(card() == 12);
        putEnv("FE10_BOT", "");
        putEnv("FE10_POR_SAVE", "off");
        CHECK(card() == -1);
        putEnv("FE10_POR_SAVE", "");
        CHECK(fe10_por_remove() == 0);
        CHECK(card() == -1);
        CHECK(fe10_por_auto(t, sizeof t) == 2);
        CHECK(fe10_por_auto_set(1) == 1);
        CHECK(card() == 12);
        put(work, "unfinished.gci", false, 13);
        CHECK(fe10_por_import((work / "unfinished.gci").string().c_str(), msg, sizeof msg) == 2);
        CHECK(card() == 12);                       /* an import without clear data has nothing to offer */
        put(work, "finished.gci", true, 14);
        CHECK(fe10_por_remove() == 1);
        CHECK(card() == -1);
        CHECK(fe10_por_import((work / "finished.gci").string().c_str(), msg, sizeof msg) == 1);
        CHECK(card() == 14);                       /* the imported one goes first */
        CHECK(fe10_por_auto(t, sizeof t) == 0);
        CHECK(fe10_por_remove() == 1);
        CHECK(card() == -1);
        CHECK(fe10_por_auto_set(1) == 1);
        put(old, "a.gci", true, 15, 9);
        CHECK(card() == 15);                       /* the one saved last, not the first folder */
        fs::remove(old / "a.gci", ec);
        int files = 0;
        for (auto& e : fs::recursive_directory_iterator(work / "profile", ec)) files += e.is_regular_file();
        CHECK(files == 2);
    }
    /* part 4: the port's folder in a game launcher's library. One layout per run: the search is made every 30 s */
    if (argc > 2) {
        putEnv("FE10_POR_SAVE", "");
        fs::remove_all(work / "por_save", ec);
        fs::remove_all(work / "profile", ec);
        const std::string how = argv[2];
        const fs::path home = work / "profile", lib = work / "my \"games\" \xC3\xA4" ;
        for (const char* v : {"APPDATA", "HOME", "XDG_DATA_HOME"}) putEnv(v, home.string());
        putEnv("SystemDrive", home.string());
#ifdef __APPLE__
        const fs::path data = home / "Library" / "Application Support";
#else
        const fs::path data = home;
#endif
#ifdef _WIN32
        const fs::path usual = home / "Recomp Library", moved = work / "my games";   /* no quotes in names there */
#else
        const fs::path usual = home / "Games" / "Recomp Library", moved = lib;
#endif
        auto put = [&](const fs::path& game, uint8_t mark, uint8_t time) {
            std::vector<uint8_t> x = g;
            uint8_t* h = x.data() + 0x40 + 0x2000;
            const uint8_t magic[8] = {0x46, 0x45, 0x38, 0x4A, 0x20, 0x05, 0x02, 0x01};
            memcpy(h + 0x40, magic, 8);
            h[0x64] = 0x20, x[0x40] = mark, x[0x28] = time;
            const fs::path dir = game / "recompdata" / "card_a";
            fs::create_directories(dir);
            FILE* f = fopen((dir / "01-GFEE-FIREEMBLEM8J.gci").string().c_str(), "wb");
            fwrite(x.data(), 1, x.size(), f);
            fclose(f);
        };
        auto json = [&](const fs::path& file, const std::string& text) {
            fs::create_directories(file.parent_path());
            FILE* f = fopen(file.string().c_str(), "wb");
            fwrite(text.data(), 1, text.size(), f);
            fclose(f);
        };
        auto quoted = [](const fs::path& p) {
            std::string o = "\"";
            for (char c : p.string()) {
                if (c == '"' || c == '\\') o += '\\';
                o += c;
            }
            return o + "\"";
        };
        int want = 31;
        if (how == "default") put(usual / "whatever", 31, 1), put(usual / "newer", want = 32, 2);
        else if (how == "library_dir") {
            put(moved / "x", 31, 1);
            json(data / "com.recomplauncher.app" / "library.json",
                 "{\"installed\": {\"a\": {\"name\": \"\\\"library_dir\\\": [\"}}, \"settings\": {\"library_dir\" : " + quoted(moved) + "}}");
        } else if (how == "library_dirs") {
            put(moved / "x", 31, 1);
            json(data / "com.recomplauncher.app" / "library.json",
                 "{\"settings\":{\"library_dir\":\"\",\"library_dirs\":[" + quoted(work / "gone") + ", " + quoted(moved) + "]}}");
        } else if (how == "game") {
            put(moved / "a" / "b" / "c", 31, 1);
            json(data / "com.recomplauncher.app" / "library.json", "{\"installed\":{\"z\":{\"path\":" + quoted(moved / "a" / "b" / "c") + "}}}");
        } else if (how == "quiver") put(data / "com.quiverlauncher.app" / "apps" / "GameCube" / "x", 31, 1);
        else if (how == "quiver_moved") {
            put(moved / "x", 31, 1);
            json(data / "com.quiverlauncher.app" / "apps-folder.json", "{\n  \"path\": " + quoted(moved) + "\n}");
        } else if (how == "beside") {
            put(moved / "por", 31, 1);
            fs::create_directories(moved / "rd" / "recompdata");
            putEnv("RECOMPLAUNCHER_DATA", (moved / "rd" / "recompdata").string());
        } else if (how == "broken") {
            want = -1;
            json(data / "com.recomplauncher.app" / "library.json", "{\"library_dir\": \"\\u12");
            json(data / "com.quiverlauncher.app" / "installs.json", "{\"dir\": [\"a\", 3, \"\\ud800\\u0041\", \"/\xFF\"");
            fs::create_directories(usual / "other game" / "recompdata" / "saves");
        }
        uint8_t fi[0x14];
        static uint8_t buf[0x200];
        int got = -1;
        if (!fe10_CARDMountAsync(0, nullptr, nullptr, nullptr)) {
            got = fe10_CARDFastOpen(0, 0, fi) || fe10_CARDReadAsync(fi, buf, sizeof buf, 0, nullptr) ? -2 : buf[0];
            fe10_CARDUnmount(0);
        }
        CHECK(got == want);
        if (got != want) fprintf(stderr, "%s: %d, not %d\n", how.c_str(), got, want);
    }
    printf("%d passed, %d failed\n", gPass, gFail);
    return gFail != 0;
}
