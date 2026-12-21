# Your own movies (HD cutscenes)

The game can show your own video files in place of the cutscenes on the disc. Only the picture is
replaced: sound, subtitles, length and skipping stay the game's own. The port comes with no
videos; use files you made from your own copies.

## Installing

Put the files in a mod folder, with the names of the movies they replace:

```
mods/
  my-movies/
    videos/
      s1.webm
      s3.webm
```

The mods folder is opened by **Open mods folder** in the mod menu (page Mods). Any folder name
works, and you only need files for the movies you want to replace. A file is looked for when its
movie starts, so no restart is needed.

- **Mods > my-movies** switches the whole folder off.
- **Textures > Movies** switches between Original and HD, also in the middle of a movie. The
  Original/HD compare key (F2) includes the movies.

## The files

- WebM with **VP9** or **VP8** video, 8 bits per channel (`yuv420p`). Sound in the file is ignored.
- Up to 4096x4096. The whole picture of the disc's movie is replaced by the whole picture of
  yours; on a 16:9 screen the movies fill it, so 1920x1080 is right.
- **The first picture must be the first picture of the disc's movie.** From there the pictures are
  chosen by time, so another frame rate (24, 30, 60) is fine. If your file ends early, the
  original picture is shown for the rest.
- If a file can't be played, the original movie is shown and the log says why.

With [ffmpeg](https://ffmpeg.org), for a part of a longer video that starts at 12:34.5 and is 148
seconds long:

```sh
ffmpeg -ss 12:34.5 -i my-video.mkv -t 148 -an -pix_fmt yuv420p \
  -c:v libvpx-vp9 -crf 24 -b:v 0 -row-mt 1 -tile-columns 2 s1.webm
```

`-tile-columns 2` lets the game decode on several processor cores; keep it for 1080p and above.

## Names

The movies are in `files/Movie/` of the extracted disc. ffmpeg and most players open the `.thp`
files, which is the easy way to find the exact start.

`gop` and `gop_no_g` (title), `chapter` and `chapter_n` (chapter cards), `s1`, `s3`, `s4`, `s6`, `s6_2`,
`s7`, `s8`, `s9`, `c01`, `c07`, `c08_12`, `c13`, `c14`, `yokoku2`, `yokoku3`, `yokoku4`.

## How it works

`port/rvl-extra/hdmovie.cpp`. The game's THP player runs unchanged. Opening and closing a movie
(`fn_80236384`, `fn_8023662C`) start and stop a worker thread that decodes ahead (libvpx, WebM
reader: nestegg, both built by `port/libvpx/libvpx.cmake`). The draw function `fn_80235FF4` asks
for the picture that belongs to the time of the THP frame on screen and binds its planes instead
of the THP's. They have the THP decoder's format (GX-tiled I8 Y/U/V, full-range BT.601), so the
game's TEV setup is used as it is; BT.709 and limited-range files are converted. A file without
colour information counts as BT.709 from 720 lines up, else BT.601.

libvpx is compiled as portable C, without its assembly, so that no platform needs an extra tool.
`-DFE10_HD_MOVIES=OFF` builds the port without the decoder.
