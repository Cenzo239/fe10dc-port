#ifndef RS_8023FD30_AUDIO_H
#define RS_8023FD30_AUDIO_H
#include "game/rS_8023FD30/types.h"
#include "game/rS_8023FD30/sndlit.h"

/* Mutex-like object with virtual lock/unlock; the first member of the sound manager. */
class SndMutex {
public:
    virtual void lock();   /* +0x08 */
    virtual void v0C();
    virtual void unlock(); /* +0x10 */
    u8 pad[0x1FF0];
};

extern "C" {
extern char lbl_80391888[];
extern SndMutex lbl_8042E798;
#if TARGET_PC
}
/* Host: the data generator gives every Wii label its own (widened) storage, but on the Wii
   the labels inside the sound manager (lbl_8042E798 .. +0x1DD0) are fields of one block that
   other files reach as lbl_8042E798 + offset (sndmgr.h views). Files that name an inner label
   must see the same memory: SND_AT(type, offset) is the view at that Wii offset. */
#define SND_AT(T, off) (*(T*)((u8*)&lbl_8042E798 + (off)))
#define lbl_8042F1B0 (&SND_AT(u8, 0xA18))   /* sound thread (OSThread) */
extern "C" {
#else
extern u8 lbl_8042F1B0[];
#endif
}

/* Scoped lock on the stack. The vtable is stored by hand so the checker can verify it. */
struct SndLock {
    void* vt;
    SndMutex* m;
    SndLock(SndMutex& x) {
        vt = lbl_80391888;
        m = &x;
        x.lock();
    }
    ~SndLock() {
        vt = lbl_80391888;
        m->unlock();
    }
};

#endif
