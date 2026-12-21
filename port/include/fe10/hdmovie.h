/* Replacement movies: <mods>/<mod>/videos/<name>.webm instead of Movie/<name>.thp.
   docs/port/HD_MOVIES.md. Implementation: port/rvl-extra/hdmovie.cpp. */
#ifndef FE10_HDMOVIE_H
#define FE10_HDMOVIE_H

#ifdef __cplusplus
extern "C" {
#endif

/* THPPlayerOpen / THPPlayerClose: name = path of the .thp, fps = its frame rate */
void fe10_hdmovie_open(const char* name, const float* fps);
void fe10_hdmovie_close(void);
/* THPPlayerDrawCurrentFrame: the picture that belongs to THP frame `frame`, as GX-tiled I8
   planes (Y: w x h, U/V: half size, full-range BT.601 like the THP decoder's). Returns 0 and
   leaves everything alone when the original picture is to be drawn. */
int fe10_hdmovie_planes(int frame, void** y, void** u, void** v, int* w, int* h);
/* THP audio decode of frame `frame`: replaces the n decoded samples (s16 pairs, right first, rate
   in Hz) by the file's sound for that time. Leaves them alone when the original is to be heard. */
void fe10_hdmovie_audio(int frame, void* pairs, unsigned n, unsigned rate);

#ifdef __cplusplus
}
#endif

#endif
