/* launcher.cpp: started by a game launcher (docs/port/LAUNCHERS.md). Launchers that read the package's
 * recomplauncher.json say so in the environment:
 *
 *   RECOMPLAUNCHER=1          a launcher started the game and keeps it up to date
 *   RECOMPLAUNCHER_DATA=DIR   everything the game writes belongs there
 *   RECOMPLAUNCHER_VERSION    only RecompLauncher itself sets it
 *
 * and on the command line, because Quiver starts a Mac app through `open`, which hands on no environment:
 *
 *   --data=DIR    the same as RECOMPLAUNCHER_DATA
 *   --game=PATH   the disc image or extracted disc (also without a launcher)
 *
 * Both become environment variables here: the restart from the mod menu (savetransfer.cpp) keeps the
 * environment, but on the Mac not these arguments. FE10_USER_DIR is the folder that everything goes to,
 * the saves too (host_main.cpp). FE10_DISC is not used for the disc: it stands for an automated run
 * without any page (setupui.cpp). Without any of these nothing changes.
 */
#include <stdlib.h>
#include <string.h>

#include <string>

#include "fe10/launcher.h"

namespace {
const char* env(const char* name) {
    const char* v = getenv(name);
    return v ? v : "";
}
void put(const char* name, const std::string& v) {
#ifdef _WIN32
    _putenv_s(name, v.c_str());
#else
    setenv(name, v.c_str(), 1);
#endif
}
bool slash(char c) {
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}
bool absolute(const std::string& p) {
#ifdef _WIN32
    return p.size() > 2 && ((p[1] == ':' && slash(p[2])) || (slash(p[0]) && slash(p[1])));
#else
    return !p.empty() && slash(p[0]);
#endif
}
/* "--name=VALUE" or "--name VALUE" at argv[i]; how many arguments it takes, 0 = something else */
int option(int argc, char** argv, int i, const char* name, std::string& value) {
    const size_t n = strlen(name);
    if (strncmp(argv[i], name, n)) return 0;
    if (argv[i][n] == '=') {
        value = argv[i] + n + 1;
        return 1;
    }
    if (argv[i][n]) return 0;
    if (i + 1 >= argc) return 1;
    value = argv[i + 1];
    return 2;
}
}  // namespace

extern "C" {

int fe10_launcher_args(int argc, char** argv) {
    std::string game, data;
    int out = 1;
    for (int i = 1; i < argc;) {
        int n = option(argc, argv, i, "--game", game);
        if (!n) n = option(argc, argv, i, "--data", data);
        if (n) i += n;
        else argv[out++] = argv[i++];
    }
    if (out < argc) argv[out] = nullptr;
    argc = out < argc ? out : argc;
    if (!game.empty()) put("FE10_LAUNCHER_GAME", game);
    if (!data.empty()) put("RECOMPLAUNCHER_DATA", data);
    data = env("RECOMPLAUNCHER_DATA");
    while (data.size() > 1 && slash(data.back())) data.pop_back();
    if (absolute(data) && !*env("FE10_USER_DIR")) put("FE10_USER_DIR", data);   /* tests set their own */
    return argc;
}

int fe10_launched(void) {
    static const int on = (*env("RECOMPLAUNCHER") && strcmp(env("RECOMPLAUNCHER"), "0")) || *env("RECOMPLAUNCHER_DATA");
    return on;
}

const char* fe10_launcher_name(void) { return *env("RECOMPLAUNCHER_VERSION") ? "RecompLauncher" : ""; }

const char* fe10_launcher_game(void) { return env("FE10_LAUNCHER_GAME"); }

}  // extern "C"
