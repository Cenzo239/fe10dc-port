#include "game/rF_8017F400/types.h"

#pragma auto_inline off

extern "C" {

extern void fn_80185A10(void* p, int mode);
extern void fn_80251838(f32 vol, int ch, const char* name); /* play BGM */
extern const char lbl_8036BCAC[]; /* "BGM_EVT_CLASS_CH..." */
extern const f32 lbl_804CE768;    /* 0.0f */
extern void fn_8023FC00(void);

/* sound-channel object (C++ class, vtable at +0) */
#if TARGET_PC
class SoundChan {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); }
    void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); }
    BOOL isPlaying() { return fe10_vcall_vt<BOOL>(this, this->fe10_vt, 0x10); }        void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); }
    void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); }
    void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); }
    void fadeOut(int ms) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24, ms); }    /* vtable +0x24 */
};
#else
class SoundChan {
public:
    virtual void v08();
    virtual void v0C();
    virtual BOOL isPlaying();        /* vtable +0x10 */
    virtual void v14();
    virtual void v18();
    virtual void v1C();
    virtual void v20();
    virtual void fadeOut(int ms);    /* vtable +0x24 */
};
#endif
extern SoundChan* fn_8024F3FC(int ch);

void fn_80185C7C(void* p)
{
    fn_80185A10(p, 0);
}

void fn_80185C84(void* p)
{
    fn_80185A10(p, 1);
}

void fn_80185C8C(void)
{
    fn_80251838(lbl_804CE768, 3, lbl_8036BCAC);
}

/* fade out BGM channel 3 over 1s */
void fn_80185CA0(void)
{
    SoundChan* c = fn_8024F3FC(3);
    if (c != NULL && c->isPlaying()) {
        c->fadeOut(1000);
    }
}

void fn_80185D08(void)
{
    fn_8023FC00();
}

}
