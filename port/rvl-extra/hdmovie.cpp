/* Replacement movies (docs/port/HD_MOVIES.md).

   The game's THP player keeps running unchanged: it reads the .thp, plays its sound and decides
   which frame is due. When an enabled mod has videos/<name>.webm, a worker thread decodes that
   file ahead, and the draw function (rI fn_80235FF4) binds the decoded planes instead of the THP
   planes. The picture is chosen by the time of the THP frame on screen, so it cannot drift from
   the sound, pausing and skipping work as before, and the file may have another frame rate.

   Pictures are handed over exactly like the THP decoder's: three GX-tiled I8 planes in full-range
   BT.601, which the game's own TEV setup turns into RGB. */
#include "fe10/hdmovie.h"

#if FE10_HD_MOVIES
#include "fe10/mods.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <dirent.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <signal.h>
#endif

#include <nestegg/nestegg.h>
#include <vpx/vp8dx.h>
#include <vpx/vpx_decoder.h>

FILE* fe10_fopen_utf8(const std::string& path);   /* dvd_rvl.cpp */

namespace {
constexpr size_t kAhead = 8;      /* decoded pictures waiting for their time */
constexpr size_t kRetired = 4;    /* pictures already shown that the GX layer may still read */
constexpr unsigned kMaxDim = 4096;
constexpr double kFirstWait = 0.5;   /* seconds the first draw waits for the first picture */
constexpr double kBackJump = 0.25;   /* the THP time went back this far: the movie looped */

struct Picture {
    double pts = 0;
    int w = 0, h = 0;
    std::vector<uint8_t> y, u, v;
};
using PicturePtr = std::unique_ptr<Picture>;

/* ---- conversion ---- */

/* YCbCr of the file -> full-range BT.601, 16.16 fixed point */
struct Matrix {
    int yOff, yy, ycb, ycr;   /* Y' */
    int bb, br, rb, rr;       /* Cb' from Cb/Cr, Cr' from Cb/Cr */
};
Matrix matrixFor(const vpx_image_t* im) {
    const bool full = im->range == VPX_CR_FULL_RANGE;
    bool bt709 = im->d_h >= 720;   /* not marked in the file: the usual rule */
    if (im->cs == VPX_CS_BT_709) bt709 = true;
    else if (im->cs == VPX_CS_BT_601 || im->cs == VPX_CS_SMPTE_170) bt709 = false;
    const double ys = full ? 1.0 : 255.0 / 219.0, cs = full ? 1.0 : 255.0 / 224.0;
    auto fx = [](double d) { return (int)(d * 65536.0 + (d < 0 ? -0.5 : 0.5)); };
    Matrix m;
    m.yOff = full ? 0 : 16;
    m.yy = fx(ys);
    if (bt709) {
        /* BT.709 YCbCr -> RGB -> BT.601 YCbCr, multiplied out */
        m.ycb = fx(0.10158 * cs), m.ycr = fx(0.19608 * cs);
        m.bb = fx(0.98985 * cs), m.br = fx(-0.11065 * cs);
        m.rb = fx(-0.07245 * cs), m.rr = fx(0.98340 * cs);
    } else {
        m.ycb = m.ycr = m.br = m.rb = 0;
        m.bb = m.rr = fx(cs);
    }
    return m;
}
inline uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* a row of an I8 texture: 8x4 blocks */
inline void tileRow(uint8_t* dst, const uint8_t* row, int w, int y) {
    const int blocks = (w + 7) / 8;
    uint8_t* d = dst + (size_t)(y / 4) * blocks * 32 + (y % 4) * 8;
    for (int b = 0; b < blocks; b++) memcpy(d + (size_t)b * 32, row + b * 8, 8);
}
size_t tiledSize(int w, int h) { return (size_t)((w + 7) / 8) * ((h + 3) / 4) * 32; }

void convert(const vpx_image_t* im, Picture& p) {
    const Matrix m = matrixFor(im);
    const int w = (int)(im->d_w & ~1u), h = (int)(im->d_h & ~1u), cw = w / 2, ch = h / 2;
    p.w = w;
    p.h = h;
    p.y.resize(tiledSize(w, h));
    p.u.resize(tiledSize(cw, ch));
    p.v.resize(tiledSize(cw, ch));
    /* chroma step per output sample (files with 4:4:4 / 4:2:2 / 4:4:0 chroma are thinned out) */
    const int sx = im->x_chroma_shift ? 1 : 2, sy = im->y_chroma_shift ? 1 : 2;
    std::vector<uint8_t> row((size_t)w + 16), rowU((size_t)cw + 16), rowV((size_t)cw + 16);
    std::vector<int> add((size_t)cw);
    for (int cy = 0; cy < ch; cy++) {
        const uint8_t* cb = im->planes[VPX_PLANE_U] + (ptrdiff_t)im->stride[VPX_PLANE_U] * cy * sy;
        const uint8_t* cr = im->planes[VPX_PLANE_V] + (ptrdiff_t)im->stride[VPX_PLANE_V] * cy * sy;
        for (int x = 0; x < cw; x++) {
            const int b = cb[x * sx] - 128, r = cr[x * sx] - 128;
            rowU[x] = clamp8(128 + ((m.bb * b + m.br * r + 32768) >> 16));
            rowV[x] = clamp8(128 + ((m.rb * b + m.rr * r + 32768) >> 16));
            add[x] = m.ycb * b + m.ycr * r + 32768;
        }
        tileRow(p.u.data(), rowU.data(), cw, cy);
        tileRow(p.v.data(), rowV.data(), cw, cy);
        for (int k = 0; k < 2; k++) {
            const uint8_t* s = im->planes[VPX_PLANE_Y] + (ptrdiff_t)im->stride[VPX_PLANE_Y] * (cy * 2 + k);
            for (int x = 0; x < cw; x++) {
                row[x * 2] = clamp8((m.yy * (s[x * 2] - m.yOff) + add[x]) >> 16);
                row[x * 2 + 1] = clamp8((m.yy * (s[x * 2 + 1] - m.yOff) + add[x]) >> 16);
            }
            tileRow(p.y.data(), row.data(), w, cy * 2 + k);
        }
    }
}

/* ---- WebM file ---- */

int64_t ioRead(void* buf, size_t n, void* f) {
    const size_t got = fread(buf, 1, n, (FILE*)f);
    return got == 0 && ferror((FILE*)f) ? -1 : (int64_t)got;
}
int ioSeek(int64_t off, int whence, void* f) {
    const int w = whence == NESTEGG_SEEK_SET ? SEEK_SET : whence == NESTEGG_SEEK_CUR ? SEEK_CUR : SEEK_END;
#ifdef _WIN32
    return _fseeki64((FILE*)f, off, w);
#else
    return fseeko((FILE*)f, (off_t)off, w);
#endif
}
int64_t ioTell(void* f) {
#ifdef _WIN32
    return _ftelli64((FILE*)f);
#else
    return (int64_t)ftello((FILE*)f);
#endif
}

class Reader {
public:
    ~Reader() { close(); }
    /* "" = opened, else what is wrong with the file */
    std::string open(const std::string& path) {
        close();
        f = fe10_fopen_utf8(path);
        if (!f) return "cannot be opened";
        nestegg_io io{ioRead, ioSeek, ioTell, f};
        if (nestegg_init(&ctx, io, nullptr, -1) != 0) {
            ctx = nullptr;
            return "is not a WebM file";
        }
        unsigned n = 0;
        nestegg_track_count(ctx, &n);
        for (track = 0; track < n; track++)
            if (nestegg_track_type(ctx, track) == NESTEGG_TRACK_VIDEO) break;
        if (track == n) return "has no video track";
        const int id = nestegg_track_codec_id(ctx, track);
        if (id != NESTEGG_CODEC_VP8 && id != NESTEGG_CODEC_VP9) return "is not VP8 or VP9 video";
        nestegg_video_params vp;
        if (nestegg_track_video_params(ctx, track, &vp) != 0) return "has no video size";
        if (vp.width < 16 || vp.height < 16 || vp.width > kMaxDim || vp.height > kMaxDim)
            return "has an unsupported size (up to 4096x4096)";
        vpx_codec_dec_cfg_t cfg{};
        cfg.threads = std::clamp(std::thread::hardware_concurrency(), 2u, 9u) - 1;
        if (vpx_codec_dec_init(&dec, id == NESTEGG_CODEC_VP8 ? vpx_codec_vp8_dx() : vpx_codec_vp9_dx(), &cfg, 0) !=
            VPX_CODEC_OK)
            return "cannot be decoded";
        decOpen = true;
        if (id == NESTEGG_CODEC_VP9) vpx_codec_control(&dec, VP9D_SET_ROW_MT, 1);
        return "";
    }
    /* next video packet, decoded: 1 = *im is a picture (valid until the next call) or null when the
       packet shows nothing, 0 = end of the file, -1 = error */
    int next(const vpx_image_t** im, double* pts) {
        *im = nullptr;
        for (;;) {
            nestegg_packet* pkt = nullptr;
            const int r = nestegg_read_packet(ctx, &pkt);
            if (r <= 0) return r;
            unsigned t = 0;
            nestegg_packet_track(pkt, &t);
            if (t != track) {
                nestegg_free_packet(pkt);
                continue;
            }
            uint64_t ns = 0;
            nestegg_packet_tstamp(pkt, &ns);
            *pts = (double)ns / 1e9;
            unsigned chunks = 0;
            nestegg_packet_count(pkt, &chunks);
            bool ok = true;
            for (unsigned i = 0; i < chunks && ok; i++) {
                unsigned char* data;
                size_t len;
                ok = nestegg_packet_data(pkt, i, &data, &len) == 0 &&
                     vpx_codec_decode(&dec, data, (unsigned)len, nullptr, 0) == VPX_CODEC_OK;
                vpx_codec_iter_t it = nullptr;
                while (vpx_image_t* got = vpx_codec_get_frame(&dec, &it)) *im = got;
            }
            nestegg_free_packet(pkt);
            return ok ? 1 : -1;
        }
    }

private:
    void close() {
        if (decOpen) vpx_codec_destroy(&dec);
        decOpen = false;
        if (ctx) nestegg_destroy(ctx);
        ctx = nullptr;
        if (f) fclose(f);
        f = nullptr;
    }
    FILE* f = nullptr;
    nestegg* ctx = nullptr;
    unsigned track = 0;
    vpx_codec_ctx_t dec{};
    bool decOpen = false;
};

/* ---- one running movie ---- */

class Movie {
public:
    Movie(std::string path, double fps) : path(std::move(path)), fps(fps) {
#ifndef _WIN32
        /* os_rvl.cpp interrupts game threads with signals; this thread and the decoder's helpers
           (which inherit the mask) are none */
        sigset_t block, old;
        sigemptyset(&block);
        sigaddset(&block, SIGUSR1);
        sigaddset(&block, SIGUSR2);
        pthread_sigmask(SIG_BLOCK, &block, &old);
#endif
        th = std::thread([this] { work(); });
#ifndef _WIN32
        pthread_sigmask(SIG_SETMASK, &old, nullptr);
#endif
    }
    ~Movie() {
        stop();
        th.join();
    }
    void stop() {
        std::lock_guard<std::mutex> l(mu);
        quit = true;
        cv.notify_all();
    }
    /* the picture for THP frame `frame`; null = draw the original */
    Picture* at(int frame) {
        const double t = frame / fps, half = 0.5 / fps;
        std::unique_lock<std::mutex> l(mu);
        if (failed) return nullptr;
        if (t < now - kBackJump) {   /* looped: decode from the start again */
            for (PicturePtr& p : ready) pool.push_back(std::move(p));
            ready.clear();
            restart = true;
            ended = false;   /* the last picture stays until the first one is there again */
        }
        now = t;
        cv.notify_all();
        if (!cur && ready.empty() && !ended && !waited) {
            waited = true;
            cv.wait_for(l, std::chrono::duration<double>(kFirstWait),
                        [this] { return !ready.empty() || ended || failed; });
        }
        while (!ready.empty() && ready.front()->pts <= t + half) {
            retire();
            cur = std::move(ready.front());
            ready.pop_front();
        }
        cv.notify_all();
        /* past the end of a file that is shorter than the THP */
        if (cur && ended && ready.empty() && t > cur->pts + 0.25) return nullptr;
        return cur.get();
    }

private:
    void retire() {
        if (!cur) return;
        old.push_back(std::move(cur));
        while (old.size() > kRetired) {
            pool.push_back(std::move(old.front()));
            old.pop_front();
        }
    }
    void fail(const char* what) {
        fprintf(stderr, "fe10: movie %s %s; the original is shown\n", path.c_str(), what);
        std::lock_guard<std::mutex> l(mu);
        failed = true;
        cv.notify_all();
    }
    void work() {
        std::unique_ptr<Reader> rd;
        for (;;) {
            double due;
            PicturePtr p;
            {
                std::unique_lock<std::mutex> l(mu);
                cv.wait(l, [this] { return quit || restart || (!ended && ready.size() < kAhead); });
                if (quit) return;
                if (restart) {
                    restart = false;
                    rd.reset();
                }
                due = now;
                if (!pool.empty()) {
                    p = std::move(pool.back());
                    pool.pop_back();
                }
            }
            if (!rd) {
                rd = std::make_unique<Reader>();
                const std::string err = rd->open(path);
                if (!err.empty()) return fail(err.c_str());
            }
            const vpx_image_t* im;
            double pts;
            const int r = rd->next(&im, &pts);
            if (r < 0) return fail("has a damaged or unsupported picture");
            if (r > 0 && im) {
                if (im->fmt & VPX_IMG_FMT_HIGHBITDEPTH || im->d_w > kMaxDim || im->d_h > kMaxDim ||
                    im->d_w < 16 || im->d_h < 16 || im->cs == VPX_CS_SRGB)
                    return fail("has an unsupported picture format (8-bit YUV is needed)");
                /* far behind (slow machine, turbo): decode on, but only convert now and then */
                if (pts < due - 0.1 && ++skipped % 8) im = nullptr;
            }
            if (r > 0 && im) {
                if (!p) p = std::make_unique<Picture>();
                convert(im, *p);
                p->pts = pts;
            }
            std::lock_guard<std::mutex> l(mu);
            if (restart || r == 0 || !im) {
                if (p) pool.push_back(std::move(p));
                if (r == 0 && !restart) ended = true;
            } else {
                ready.push_back(std::move(p));
            }
            cv.notify_all();
        }
    }

    const std::string path;
    const double fps;
    std::mutex mu;
    std::condition_variable cv;
    std::deque<PicturePtr> ready, old;
    std::vector<PicturePtr> pool;
    PicturePtr cur;
    double now = 0;
    unsigned skipped = 0;   /* worker only */
    bool waited = false, quit = false, restart = false, ended = false, failed = false;
    std::thread th;
};

/* game thread only. A closed movie stays until the next one closes: its last picture may still
   be queued in the GX layer. */
auto& gMovie = *new std::unique_ptr<Movie>;    /* never destroyed: game threads run until the process ends */
auto& gClosed = *new std::unique_ptr<Movie>;

std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
std::vector<std::string> listDir(const std::string& dir) {
    std::vector<std::string> out;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d))
            if (e->d_name[0] != '.') out.push_back(e->d_name);
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}
/* videos/<name>.webm of the first enabled mod (by folder name) that has it */
std::string findVideo(const std::string& name) {
    const std::string mods = fe10_mods_dir(), want = lower(name) + ".webm";
    for (const std::string& id : listDir(mods)) {
        if (!fe10_mod_enabled(mods.c_str(), id.c_str())) continue;
        const std::string variant = fe10_mod_variant(mods.c_str(), id.c_str());
        const std::string dir = mods + "/" + id + (variant.empty() ? "" : "/" + variant) + "/videos";
        for (const std::string& f : listDir(dir))
            if (lower(f) == want) return dir + "/" + f;
    }
    return "";
}
}  // namespace

extern "C" {
void fe10_hdmovie_close(void) {
    if (!gMovie) return;
    gMovie->stop();
    gClosed = std::move(gMovie);
}
void fe10_hdmovie_open(const char* name, const float* fps) {
    fe10_hdmovie_close();
    std::string n = name;
    n.erase(0, n.find_last_of('/') + 1);   /* npos + 1 = 0 */
    n.erase(std::min(n.size(), n.find_last_of('.')));
    const std::string path = findVideo(n);
    if (path.empty() || !(*fps > 1.0f && *fps < 240.0f)) return;
    fprintf(stderr, "fe10: movie %s -> %s\n", name, path.c_str());
    gMovie = std::make_unique<Movie>(path, *fps);
}
int fe10_hdmovie_planes(int frame, void** y, void** u, void** v, int* w, int* h) {
    if (!gMovie || frame < 0) return 0;
    Picture* p = gMovie->at(frame);
    /* checked last, so that the switch works in the middle of a movie */
    if (!p || strcmp(fe10_setting("textures.movies", "hd"), "original") == 0) return 0;
    *y = p->y.data();
    *u = p->u.data();
    *v = p->v.data();
    *w = p->w;
    *h = p->h;
    return 1;
}
}

#else   /* build without the decoder */
extern "C" {
void fe10_hdmovie_open(const char*, const float*) {}
void fe10_hdmovie_close(void) {}
int fe10_hdmovie_planes(int, void**, void**, void**, int*, int*) { return 0; }
}
#endif
