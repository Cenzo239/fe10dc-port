/* modbuild.cpp: "Mods from your disc" (docs/port/RELEASE.md). A release holds no mods made from
 * the game; this page builds them from the player's own game files with the bundled Python and
 * tools/mods/build_all.py, and lets the player point the game at an HD texture pack folder.
 *
 * Shown as a page before the game on the first start (setupui.cpp; settings.ini mods.setup =
 * done afterwards; the game then starts with the new mods) and as a window from the mod menu
 * ("Build Mods from Disc..."), where new mods are used after a restart.
 *
 * Where the builder is (fe10_modbuilder_dir):
 *   FE10_MODBUILDER  a folder with tools/mods/build_all.py   default: app bundle
 *   FE10_MODBUILDER_PY  its Python                             Contents/Resources/modbuilder/,
 *     AppImage $APPDIR/usr/share/radiant-dawn/modbuilder/, Windows / Linux modbuilder/ next to
 *     fe10_host, else the checkout the program was built in (a parent folder of the program)
 *   with python/ (python-build-standalone or the embeddable Python), glyphs/ (pre-rendered
 *   button glyphs, Kenney Input Prompts, CC0) and, outside macOS, fonts/ (latin.otf, jp.otf).
 * HD texture folder: settings.ini textures.hd_folder (any Dolphin-format pack, used in place).
 * The scripts run without -I: Python's -I drops the script's own folder from sys.path, and
 * the builder scripts import their siblings (the Path of Radiance port lost its battle model
 * poses that way).
 */
#include <imgui.h>

#include "fe10/mods.h"
#include "fe10/setup.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

extern "C" {
const char* fe10_dvd_root(void);                               /* dvd_rvl.cpp, once the game runs */
void fe10_pick_folder_async(const char* prompt);              /* modtools.cpp */
int fe10_pick_folder_poll(char* buf, size_t n);
int fe10_pick_folder_busy(void);
void fe10_restart_game(void);                                  /* savetransfer.cpp */
}
extern std::string gSetupFiles;                                /* setupui.cpp */
void fe10_mods_hd_folder_set(const char* path);                /* mods.cpp */

namespace {

struct Step {
    const char* id;
    const char* title;
    const char* about;
    bool want = true;
    int done = 0, total = 0;
    int state = 0;      /* 0 waiting, 1 running, 2 ok, 3 failed, 4 skipped */
    std::string msg;
};
Step gSteps[] = {
    {"font", "Sharp font", "Game fonts redrawn with a vector font, crisp at high resolution"},
    {"icons", "Controller button icons", "Xbox, PlayStation and Switch glyphs in the button prompts"},
    {"props", "Rounder map props", "Round barrels, wheels and columns on the maps (a few minutes)"},
    {"models", "Battle models on the map",
     "Units stand and walk on the map with their battle models (3 to 20 minutes, depending on the computer; also later from the mod menu)", false},
};

std::atomic<bool> gOpen{false};
std::atomic<int> gPhase{0};          /* 0 ask, 1 running, 2 finished */
std::mutex gLock;                    /* gSteps progress, gDiscStep, gLog */
int gDiscDone, gDiscTotal;
std::string gLast;                   /* the builder's last line (log) */
#ifdef _WIN32
std::mutex gJobLock;
HANDLE gJob;                         /* the running builder and its children (gJobLock) */
#else
std::atomic<pid_t> gPid{0};
#endif
std::atomic<bool> gChoosing{false};
std::string gChosen;                 /* folder from the chooser thread (gLock) */
std::atomic<bool> gChosenReady{false};

#ifdef _WIN32
std::wstring wide(const std::string& s) {
    int k = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (k <= 0) return L"";
    std::wstring w((size_t)k, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], k);
    w.resize((size_t)k - 1);
    return w;
}
std::wstring exePathW() {
    wchar_t w[4096];
    DWORD n = GetModuleFileNameW(nullptr, w, 4096);
    return n && n < 4096 ? std::wstring(w, n) : L"";
}
#endif

std::string exeDir() {
#if defined(_WIN32)
    if (std::wstring w = exePathW(); !w.empty()) return fs::path(w).parent_path().string();
#elif defined(__APPLE__)
    char p[4096];
    uint32_t n = sizeof p;
    if (_NSGetExecutablePath(p, &n) == 0) return fs::path(p).parent_path().string();
#else
    std::error_code ec;
    auto p = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path().string();
#endif
    return ".";
}

/* the builder: script, Python, package folder (glyphs, fonts) */
struct Builder {
    std::string script, py, dir;
};
Builder findBuilder() {
    Builder b;
    std::error_code ec;
    std::vector<fs::path> dirs;
    if (const char* s = getenv("FE10_MODBUILDER"); s && *s) dirs.push_back(s);
#if defined(__APPLE__)
    dirs.push_back(fs::path(exeDir()) / ".." / "Resources" / "modbuilder");
#else
    if (const char* a = getenv("APPDIR"); a && *a) dirs.push_back(fs::path(a) / "usr" / "share" / "radiant-dawn" / "modbuilder");
    dirs.push_back(fs::path(exeDir()) / "modbuilder");
#endif
    /* a checkout: the program is build/port-gfx/fe10_host */
    for (fs::path d = fs::path(exeDir()); !d.empty() && d != d.parent_path(); d = d.parent_path()) dirs.push_back(d);
    for (auto& d : dirs)
        if (fs::is_regular_file(d / "tools" / "mods" / "build_all.py", ec)) {
            b.dir = fs::weakly_canonical(d, ec).string();
            b.script = (fs::path(b.dir) / "tools" / "mods" / "build_all.py").string();
            for (const char* rel : {"python/bin/python3", "python/python.exe", "build/venv/bin/python3", "build/venv/Scripts/python.exe"})
                if (fs::exists(fs::path(b.dir) / rel, ec)) {
                    b.py = (fs::path(b.dir) / rel).string();
                    break;
                }
            break;
        }
    if (const char* s = getenv("FE10_MODBUILDER_PY"); s && *s) b.py = s;
#ifdef _WIN32
    if (b.py.empty()) b.py = "python.exe";
#else
    if (b.py.empty()) b.py = "python3";
#endif
    return b;
}

void handleLine(const std::string& l) {
    std::lock_guard<std::mutex> g(gLock);
    gLast = l;
    char id[32] = "";
    int a = 0, b = 0;
    auto step = [&](const char* s) -> Step* {
        for (auto& x : gSteps)
            if (!strcmp(x.id, s)) return &x;
        return nullptr;
    };
    if (sscanf(l.c_str(), "PROGRESS %31s %d %d", id, &a, &b) == 3) {
        if (!strcmp(id, "disc")) gDiscDone = a, gDiscTotal = b;
        else if (Step* s = step(id)) s->done = a, s->total = b;
    } else if (sscanf(l.c_str(), "STEP %31s", id) == 1) {
        if (Step* s = step(id)) s->state = 1;
    } else if (sscanf(l.c_str(), "OK %31s", id) == 1) {
        if (!strcmp(id, "disc")) gDiscDone = gDiscTotal = 1;
        else if (Step* s = step(id)) s->state = 2, s->done = s->total = 1;
    } else if (sscanf(l.c_str(), "FAIL %31s", id) == 1) {
        if (Step* s = step(id)) {
            s->state = 3;
            size_t p = l.find(' ', 5 + strlen(id));
            s->msg = p == std::string::npos ? "" : l.substr(p + 1);
        }
    }
}

/* the builder's output so far: whole lines to the log and the window */
void takeLines(std::string& buf) {
    size_t nl;
    while ((nl = buf.find('\n')) != std::string::npos) {
        std::string l = buf.substr(0, nl);
        buf.erase(0, nl + 1);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        fprintf(stderr, "fe10-modbuild: %s\n", l.c_str());
        handleLine(l);
    }
}
/* the builder has ended: steps it did not finish have failed */
void builderEnded() {
    {
        std::lock_guard<std::mutex> g(gLock);
        for (auto& s : gSteps)
            if (s.want && s.state < 2) s.state = 3, s.msg = s.msg.empty() ? "stopped" : s.msg;
    }
    gPhase = 2;
}
void builderNotStarted(const std::string& py) {
    {
        std::lock_guard<std::mutex> g(gLock);
        for (auto& s : gSteps)
            if (s.want) s.state = 3, s.msg = "the mod builder could not be started (" + py + ")";
    }
    gPhase = 2;
}

#ifdef _WIN32
/* one argument quoted for CommandLineToArgvW / the C runtime */
std::wstring quoted(const std::wstring& a) {
    std::wstring o = L"\"";
    size_t bs = 0;
    for (wchar_t c : a) {
        if (c == L'\\') {
            bs++;
            continue;
        }
        o.append(c == L'"' ? 2 * bs + 1 : bs, L'\\');
        bs = 0;
        o += c;
    }
    o.append(2 * bs, L'\\');
    return o + L"\"";
}

/* a folder this build wrote to; the processes of a cancelled build may need a moment to let go */
void removeTree(const fs::path& p) {
    std::error_code ec;
    for (int k = 0; k < 50; k++) {
        fs::remove_all(p, ec);
        if (!ec) return;
        Sleep(100);
    }
    fprintf(stderr, "fe10-modbuild: %s not removed\n", p.string().c_str());
}

/* starts the builder without a console window, stdout into a pipe, stderr into the log. It runs
   in a job with the scripts it starts: Cancel and the end of the game stop all of them. */
bool spawnBuilder(const std::vector<std::string>& args, HANDLE& out, HANDLE& process) {
    std::wstring cmd;
    for (auto& a : args) cmd += (cmd.empty() ? L"" : L" ") + quoted(wide(a));
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr, err = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, nullptr);
    int fd = _fileno(stderr);
    HANDLE log = fd >= 0 ? (HANDLE)_get_osfhandle(fd) : INVALID_HANDLE_VALUE;
    if (log == INVALID_HANDLE_VALUE || log == (HANDLE)-2 ||
        !DuplicateHandle(GetCurrentProcess(), log, GetCurrentProcess(), &err, 0, TRUE, DUPLICATE_SAME_ACCESS))
        err = nullptr;
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);

    /* only these handles go to the child (not the game's files) */
    HANDLE inherit[3] = {wr, nul, err};
    SIZE_T n = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &n);
    std::vector<char> mem(n);
    auto* al = (LPPROC_THREAD_ATTRIBUTE_LIST)mem.data();
    STARTUPINFOEXW si = {};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nul;
    si.StartupInfo.hStdOutput = wr;
    si.StartupInfo.hStdError = err ? err : nul;
    PROCESS_INFORMATION pi = {};
    bool ok = false;
    if (job && nul != INVALID_HANDLE_VALUE && InitializeProcThreadAttributeList(al, 1, 0, &n)) {
        si.lpAttributeList = al;
        ok = UpdateProcThreadAttribute(al, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit,
                                       (err ? 3 : 2) * sizeof(HANDLE), nullptr, nullptr) &&
             CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE,
                            CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                            &si.StartupInfo, &pi);
        DeleteProcThreadAttributeList(al);
    }
    if (ok && !AssignProcessToJobObject(job, pi.hProcess)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        ok = false;
    }
    if (!ok) fprintf(stderr, "fe10-modbuild: cannot start %s (error %lu)\n", args[0].c_str(), GetLastError());
    CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (err) CloseHandle(err);
    if (!ok) {
        CloseHandle(rd);
        if (job) CloseHandle(job);
        return false;
    }
    {
        std::lock_guard<std::mutex> g(gJobLock);
        gJob = job;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    out = rd;
    process = pi.hProcess;
    return true;
}

void cancelBuilder() {
    std::lock_guard<std::mutex> g(gJobLock);
    if (gJob) TerminateJobObject(gJob, 1);
}

void runBuilder(std::vector<std::string> args) {
    /* the disc files of a build (1.3 GB): a fixed folder, so that a stopped build (Cancel, the
       game closed) leaves nothing behind for good */
    fs::path user = fe10_user_dir(), work = user / "modbuild-work";
    removeTree(work);
    args.insert(args.end(), {"--work", work.string()});
    HANDLE out, process;
    if (!spawnBuilder(args, out, process)) {
        builderNotStarted(args[0]);
        return;
    }
    std::string buf;
    char tmp[4096];
    DWORD n;
    while (ReadFile(out, tmp, sizeof tmp, &n, nullptr) && n) {
        buf.append(tmp, n);
        takeLines(buf);
    }
    CloseHandle(out);
    WaitForSingleObject(process, INFINITE);
    CloseHandle(process);
    {
        std::lock_guard<std::mutex> g(gJobLock);
        CloseHandle(gJob);
        gJob = nullptr;
    }
    removeTree(work);
    removeTree(user / "mods" / ".building");
    builderEnded();
}
#else
void cancelBuilder() {
    if (gPid.load() > 0) kill(gPid.load(), SIGTERM);
}

void runBuilder(std::vector<std::string> args) {
    std::vector<char*> av;
    for (auto& s : args) av.push_back(const_cast<char*>(s.c_str()));
    av.push_back(nullptr);
    int pfd[2];
    if (pipe(pfd) != 0) {
        handleLine("FAIL disc cannot start the builder");
        gPhase = 2;
        return;
    }
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, pfd[1], 1);
    posix_spawn_file_actions_addclose(&fa, pfd[0]);
    pid_t pid = 0;
    int rc = posix_spawnp(&pid, av[0], &fa, nullptr, av.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    close(pfd[1]);
    if (rc != 0) {
        close(pfd[0]);
        builderNotStarted(args[0]);
        return;
    }
    gPid = pid;
    std::string buf;
    char tmp[4096];
    ssize_t n;
    while ((n = read(pfd[0], tmp, sizeof tmp)) > 0) {
        buf.append(tmp, (size_t)n);
        takeLines(buf);
    }
    close(pfd[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    gPid = 0;
    builderEnded();
}
#endif

void start() {
    Builder b = findBuilder();
    std::string only;
    for (auto& s : gSteps) {
        s.state = s.want ? 0 : 4;
        s.done = s.total = 0;
        s.msg.clear();
        if (s.want) only += (only.empty() ? "" : ",") + std::string(s.id);
    }
    if (only.empty()) return;
    gDiscDone = gDiscTotal = 0;
    /* -B: no .pyc files written into the (signed, maybe read-only) app package */
    /* the first-start pages know the folder before the game set its root; the menu later uses
       the game's (made absolute: the builder runs in its own folder) */
    std::string files = gSetupFiles;
    if (files.empty())
        if (const char* r = fe10_dvd_root(); r && *r) files = fs::absolute(r).string();
    std::vector<std::string> a = {b.py, "-B", "-E", "-s", "-X", "utf8", b.script, "--files", files, "--mods",
                                  fe10_mods_dir(), "--only", only};
    if (!b.dir.empty()) {
        std::error_code ec;
        fs::path g = fs::path(b.dir) / "glyphs";
        if (fs::is_directory(g, ec)) a.insert(a.end(), {"--glyphs", g.string()});
        fs::path f = fs::path(b.dir) / "fonts";
        if (fs::is_regular_file(f / "latin.otf", ec)) a.insert(a.end(), {"--latin", (f / "latin.otf").string()});
        if (fs::is_regular_file(f / "jp.otf", ec)) a.insert(a.end(), {"--jp", (f / "jp.otf").string()});
    }
    if (const char* hd = fe10_setting("textures.hd_folder", ""); hd && *hd) a.insert(a.end(), {"--hd", hd});
    if (const char* g = getenv("FE10_MODBUILDER_GLYPHS"); g && *g) a.insert(a.end(), {"--glyphs", g});
    gPhase = 1;
    std::thread(runBuilder, a).detach();
}

void restart() { fe10_restart_game(); }

std::string gHdError;   /* why the folder chosen last was not taken; under gLock */

/* is there a Dolphin texture file in this folder or below? */
bool hasTextures(const fs::path& dir) {
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied |
                                                             fs::directory_options::follow_directory_symlink, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->path().filename().native().compare(0, 5, fs::path("tex1_").native()) == 0) return true;
    return false;
}

void chooseHd() {
    if (gChoosing.exchange(true)) return;
    fe10_pick_folder_async("Choose the folder of your HD texture pack (Dolphin format, tex1_ files)");
}

/* main / game thread: a folder the chooser returned becomes textures.hd_folder */
void takeChosen() {
    if (!gChoosing.load()) return;
    char buf[4096];
    if (!fe10_pick_folder_poll(buf, sizeof buf)) return;
    gChoosing = false;
    if (!*buf) return;
    const bool ok = hasTextures(buf);
    {
        std::lock_guard<std::mutex> g(gLock);
        gHdError = ok ? "" : "That folder has no texture files (tex1_...) in it or its subfolders.";
    }
    if (!ok) return;
    fe10_mods_hd_folder_set(buf);
    fprintf(stderr, "fe10-modbuild: HD texture folder %s\n", buf);
}

void hdRow() {
    takeChosen();
    const char* hd0 = fe10_setting("textures.hd_folder", "");
    std::string hdS = hd0 ? hd0 : "";
    const char* hd = hdS.c_str();
    const bool have = hd && *hd;
    fe10ui::heading("HD textures (your own pack)");
    fe10ui::hint("Choose the unpacked folder of your pack, for example hd-textures. Any name works: the game looks for "
                "Dolphin texture files (tex1_...) in it and its subfolders. It is used in place, not copied.");
    if (have) fe10ui::text(hd);
    ImGui::BeginDisabled(gChoosing.load());
    if (fe10ui::button(have ? "Change Folder..." : "Choose Folder...", fe10ui::Secondary) || fe10ui::autoPress("hd")) chooseHd();
    ImGui::EndDisabled();
    if (have) {
        ImGui::SameLine();
        if (fe10ui::button("Remove", fe10ui::Secondary)) fe10_mods_hd_folder_set("");
    }
    std::string e;
    {
        std::lock_guard<std::mutex> g(gLock);
        e = gHdError;
    }
    if (!e.empty()) fe10ui::error(e.c_str());
}

/* the page / window; setup = before the game starts (setup.cpp): no restart needed afterwards.
   true = leave it */
bool draw(bool setup) {
    const int phase = gPhase.load();
    bool leave = false;
    if (phase == 0) {
        fe10ui::beginPanel("Mods from your disc", setup);
        fe10ui::text("These extras are made from your own copy of the game and saved only on this computer. "
                    "You can switch each one on or off in the mod menu (F1) later.");
        fe10ui::gap(4);
        bool any = false;
        for (auto& s : gSteps) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4 * fe10ui::scale(), 3 * fe10ui::scale()));
            ImGui::Checkbox(s.title, &s.want);
            ImGui::PopStyleVar();
            ImGui::Indent();
            fe10ui::hint(s.about);
            ImGui::Unindent();
            any |= s.want;
        }
        fe10ui::gap(6);
        hdRow();
        fe10ui::beginFooter();
        if (any) {
            if (fe10ui::footerButton("Build Mods", fe10ui::Primary) || fe10ui::autoPress("build")) start();
            if (fe10ui::footerButton(setup ? "Skip" : "Later", fe10ui::Secondary) || fe10ui::autoPress("skip")) leave = true;
        } else if (fe10ui::footerButton(setup ? "Start Game" : "Close", fe10ui::Primary)) {
            leave = true;
        }
        fe10ui::endPanel();
        return leave;
    }

    std::lock_guard<std::mutex> g(gLock);
    bool anyOk = false, allOk = true;
    for (auto& s : gSteps)
        if (s.state != 4) anyOk |= s.state == 2, allOk &= s.state == 2;
    fe10ui::beginPanel(phase == 1 ? "Building your mods" : allOk ? "Your mods are ready" : "Some mods were not built", setup);
    if (phase == 1)
        fe10ui::text(setup ? "This takes a few minutes. The game starts as soon as they are ready."
                          : "This takes a few minutes. The game waits.");
    else if (setup)
        fe10ui::text(allOk ? "Starting the game..." : "You can start the game anyway and try again later from the mod menu (F1).");
    else
        fe10ui::text(anyOk ? "The new mods are used after a restart of the game." : "You can try again from the mod menu (F1).");
    fe10ui::gap(8);
    for (auto& s : gSteps) {
        if (s.state == 4) continue;
        const float f = s.state == 2 ? 1.f : s.total ? (float)s.done / (float)s.total : 0.f;
        fe10ui::progress(s.title, f, s.state == 2 ? "Done" : s.state == 3 ? "Failed" : s.state == 1 ? "Working..." : "Waiting",
                        s.state == 3);
        if (s.state == 3 && !s.msg.empty()) {
            ImGui::PushID(s.id);
            fe10ui::error(s.msg.c_str());
            ImGui::PopID();
        }
    }
    fe10ui::gap(4);
    fe10ui::hint(("Saved to " + fs::path(fe10_mods_dir()).make_preferred().string()).c_str());
    fe10ui::beginFooter();
    static int readyFrames;
    if (phase == 1) {
        readyFrames = 0;
        if (fe10ui::footerButton("Cancel", fe10ui::Secondary) || fe10ui::autoPress("cancel")) cancelBuilder();
    } else if (setup) {
        if (allOk) {
            leave = ++readyFrames > 90;   /* long enough to read it */
        } else {
            if (fe10ui::footerButton("Start Game", fe10ui::Primary) || fe10ui::autoPress("go")) leave = true;
            if (fe10ui::footerButton("Back", fe10ui::Secondary)) gPhase = 0;
        }
    } else {
        if (anyOk && (fe10ui::footerButton("Restart Now", fe10ui::Primary) || fe10ui::autoPress("again"))) restart();
        if (fe10ui::footerButton(anyOk ? "Later" : "Close", fe10ui::Secondary)) leave = true;
    }
    fe10ui::endPanel();
    if (leave) gPhase = 0;
    return leave;
}

}  // namespace

/* setup.cpp: before the game starts */
bool fe10_modbuild_setup_page(void) {
    if (!draw(true)) return false;
    fe10_setting_set("mods.setup", "done");   /* only now: a start broken off here asks again */
    fe10_settings_save();
    return true;
}
void fe10_modbuild_stop(void) {
    if (gPhase.load() != 1) return;
    cancelBuilder();
    for (int k = 0; k < 100 && gPhase.load() == 1; k++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
}
std::string fe10_modbuilder_dir(void) { return findBuilder().dir; }
std::string fe10_modbuilder_python(void) { return findBuilder().py; }

/* game thread, inside an ImGui frame (mods.cpp fe10_mods_frame) */
void fe10_modbuild_frame(void) {
    takeChosen();   /* the mod menu's "Load HD Textures" (fe10_modbuild_choose_hd) */
    if (!gOpen.load()) return;
    fe10ui::Look look;
    if (draw(false)) gOpen = false;
}
int fe10_modbuild_open(void) { return gOpen.load(); }
void fe10_modbuild_show(void) {
    if (gPhase.load() == 2) gPhase = 0;
    if (gPhase.load() == 0)
        for (auto& s : gSteps) s.want = true;
    gOpen = true;
}
