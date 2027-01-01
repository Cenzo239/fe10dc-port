/* fe10/launcher.h: started by a game launcher such as RecompLauncher or Quiver (launcher.cpp,
   docs/port/LAUNCHERS.md) */
#ifndef FE10_LAUNCHER_H
#define FE10_LAUNCHER_H
#ifdef __cplusplus
extern "C" {
#endif
/* first thing in main(): takes --game and --data out of the command line. Returns the new argc */
int fe10_launcher_args(int argc, char** argv);
int fe10_launched(void);               /* 1: a launcher installs and updates this copy */
const char* fe10_launcher_name(void);  /* "RecompLauncher", "" = a launcher that does not say its name */
const char* fe10_launcher_game(void);  /* --game: the disc image or extracted disc, "" = none */
#ifdef __cplusplus
}
#endif
#endif
