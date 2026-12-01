// AI driver (0x8019309C-0x80198F14): the per-car AI behind each computer opponent - tunables
// ("moveout_timer_f", "pass_hys_min", ...), wake/sleep/pit/wreck messages, racing-line following,
// passing and pushing, overheat and turbo management, and the per-frame steering and throttle.
// Written against raw field offsets (the AIDriver object is 0x30C bytes). Names are guesses apart from
// the strings.
#include "game/buildquery.h"
#include "game/common.h"
#include "game/proxer.h"
#include "game/aiexc.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/rvec.h"
#include "game/rigid.h"
#include "macros.h"
#include <string.h>
#include "game/mathutil.h"

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))
#define VCALL(T, p, slot) ((T)(*(void**)(*(u8**)(p) + (slot))))

// A vector copied as words (array member).
struct PVec3 {
    f32 v[3];
};

// A mixed view: the car's DeityCar (car + 0x270, fn_801B2ED0; slot 0x08 = Reset) and the car's value table
// (car + 0x2C0). Its 0x08 is NOT a destructor; the destructor-first classes use VFollow/VMode/VSelf below.
class VIface {
public:
    virtual void v08(void);
    virtual void v0C(int a);
    virtual u8* v10(void);
    virtual void v14(void);
    virtual u8* v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual f32 v28(const char* k);
    virtual void v2C(void);
    virtual void v30(int a);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual void v5C(void);
    virtual void v60(void);
    virtual void v64(void);
    virtual void v68(void);
    virtual void v6C(void);
    virtual void v70(void);
    virtual void v74(void);
    virtual void v78(void);
    virtual void v7C(void);
    virtual void v80(void);
    virtual void v84(void);
    virtual void v88(void);
    virtual void v8C(void);
    virtual void v90(void);
    virtual void v94(void);
    virtual void v98(void);
    virtual void v9C(void);
    virtual void vA0(void);
    virtual void vA4(void);
    virtual void vA8(void);
    virtual void vAC(s32 a);
};

// The AI driver itself (lbl_80333348: AIDriver_vf08 is its destructor).
class VSelf {
public:
    virtual ~VSelf(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
};

// The driver's two LineFollowers (d + 0x168 / 0x19C): destructor at 0x08, SetLine at 0x0C.
class VFollow {
public:
    virtual ~VFollow(void);
    virtual void SetLine(int line);
};

// The game mode (fn_801B83A0, GameMode family: destructor at 0x08).
class VMode {
public:
    virtual ~VMode(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual void v5C(void);
    virtual void v60(void);
    virtual void v64(void);
    virtual void v68(void);
    virtual void v6C(void);
    virtual void v70(void);
    virtual void v74(void);
    virtual void v78(void);
    virtual void v7C(void);
    virtual void v80(void);
    virtual void v84(void);
    virtual void v88(void);
    virtual void v8C(void);
    virtual void v90(void);
    virtual void v94(void);
    virtual void v98(void);
    virtual void v9C(void);
    virtual void vA0(void);
    virtual void vA4(void);
    virtual void vA8(void);
    virtual void vAC(s32 a);
};

#define VI(p) ((VIface*)(p))

int IsLoadingActive(void);

extern "C" {
void fn_802E317C(const char* fmt, ...);  // fatal
void fn_802E30C8(const char* fmt, ...);  // warning print
f32 PSVECDotProduct(const void* a, const void* b);
f32 PSVECMag(const void* a);
double sqrt(double x);
double fmod(double x, double y);
f32 fn_80129DC4(int seed, f32 lo, f32 hi);  // random float
int fn_80129D18(int seed, int n);           // random int
void fn_8023E52C(void* a);
u8* fn_8017960C(s32 id);
// LineFollower's constructor and destructor (idealline.cpp) for the driver's two line followers at 0x168 and
// 0x19C. The constructor is called by its mangled name (the driver here is a byte buffer, not a class with
// LineFollower members; placement new would add a null test retail lacks); the destructor is called as a member.
void __ct__12LineFollowerFv(void* p);
void fn_80134CD4(s32 car, void* out);
f32* fn_80137C54(int a);
int fn_801769B8(void);
u32 fn_801769A8(void);
f32 fn_80134B58(void* tune, f32 def);
void fn_8013B6A4(s32 car, f32 v);
s32 GetSkillEntry(s32 car);
int fn_801667F0(void);
void fn_801B30D0(s32 car);
int fn_801B8570(s32 car);
f32 CalculateFrameTime(void);
void fn_801B30E0(s32 car);
void fn_8018ADB4(void* car, f32 v);
void fn_8018ADAC(void* car, f32 v);
void fn_8018ADBC(void* car, f32 v);
void fn_8018AE24(void* car, int v);
void fn_8018AF04(void* car);
void fn_8018A174(void* car);
void* fn_801B83A0(void);
f32 fn_8013B744(s32 car);
f32 fn_801671FC(s32 car);
int fn_801B89F8(void);
s32 fn_801B2F24(void);
s32 fn_801B2F40(s32 i);
f32 fn_80137850(u8* p);
void* fn_801B2ED0(s32 id);
s32 fn_801671AC(s32 car);
int fn_8015FBCC(void* car, V2* out, int a, s32 o);
int fn_80167544(s32 car);
}

extern Proxer* lbl_8055E0D0;
extern u32 lbl_8055D430;
extern s32 lbl_8055E3C4;
extern f32 lbl_8055E3C8;
extern f32 __float_epsilon[];

struct AIVecBase {
    ~AIVecBase(void) { data = 0; }
    u8* data;  // offset 0x0
};

struct AIVec : AIVecBase {
    AIVec(void) {
        cap = 0x80;
        data = buf;
        count = 0;
        unkC = 0;
    }
    ~AIVec(void) {}
    s32 cap;   // offset 0x4
    s32 count; // offset 0x8
    s32 unkC;  // offset 0xC
    u8 buf[0x600];
};

extern u8* lbl_804348E8[8];  // cars (defined in carbody.cpp, the owner of 0x804348E8)
u8* lbl_804349C0[8];  // AI drivers by car
struct DriverList {
    u8* items[8];
    s32 count;
} lbl_804349E0;

f32 lbl_8055A488 = 100000.0f;
f32 lbl_8055A48C = -100000.0f;

ModuleTag lbl_8055E530;
UnkStaticFFFF lbl_8055E538;
UnkStaticFFFF lbl_8055E53C;
s32 lbl_8055E540;  // race kind
f32 lbl_8055E544;
f32 lbl_8055E548;
f32 lbl_8055E54C;
s32 lbl_8055E550;  // live AI drivers
f32 lbl_8055E554;
f32 lbl_8055E558;
f32 lbl_8055E55C;
f32 lbl_8055E560;
f32 lbl_8055E564;
f32 lbl_8055E568;
f32 lbl_8055E56C;
f32 lbl_8055E570;
bool lbl_8055E574;
s32 lbl_8055E578;
f32 lbl_8055E57C;
u8 lbl_8055E580;
f32 lbl_8055E584;
f32 lbl_8055E588;
AIVec lbl_80434A10;

#define CAR(d) PTR(d, 0x294)

// The controller's car link: 0x290 car index, 0x294 the car's body. Some code reaches the body through the
// const accessor, whose read MWCC does not merge with a plain CAR(d) read.
struct AICarLink {
    u8 pad[0x290];
    s32 id;
    RigidBody* body;
    RigidBody* Body() const { return body; }
};
#define LINK(d) ((const AICarLink*)(d))
#define CARID(d) S32(d, 0x290)

// Helpers unproven (names and existence): the forms that keep retail's unfolded identities, single constant loads
// and operand order where a plain literal does not.
static inline f32 AiRamp(f32 v, f32 lo, f32 range) { return (v - lo) / range; }
static inline f32 AiSpan(f32 lo, f32 hi) { return hi - lo; }
static inline f32 AiAdd(f32 a, f32 b) { return a + b; }
static inline void AiScale(f32* o, const f32* v, f32 k) { o[0] = v[0] * k; o[1] = v[1] * k; o[2] = v[2] * k; }

static inline f32 Clamp01(f32 x) {
    x = 1.0f < x ? 1.0f : x;
    return x > 0.0f ? x : 0.0f;
}

#include "game/idriver.h"

/* Class name unproven */
// A driver that keeps itself in lbl_804349E0: its out-of-line destructor (retail fn_80198DD0) unregisters it, which
// is what makes this unit emit its table (retail lbl_80333390). Init/Start/Stop stay pure (null slots).
class ListedDriver : public IDriver {
public:
    virtual ~ListedDriver(void);
    virtual void v48(void) = 0;  // called on every listed driver (slot 0x48); name unproven
};

// The AI driver (aidriver.cpp's new AIDriver). Its overrides keep their raw-offset bodies (d = this).
class AIDriver : public IDriver {
public:
    AIDriver(void);
    virtual ~AIDriver(void);
    virtual void Init(void* car, void* q);
    virtual u32 Flags(void);
    virtual void Start(void);
    virtual void Stop(void);
    virtual void vf30(void);
    virtual void vf38(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void vf3C(const RVec3* pt, RVec3* imp, int a, u8* other);
    virtual void vf44(void);
    u8 pad04[0x64];
    /* Helper name unproven */
    struct State {
        State(void) {
            s68 = 0;
            s70 = 10000;
            f6C = 0.0f;
            s78 = 0;
            s90 = -1;
            u8C = 0;
            sA0 = 0;
            sB8 = -1;
            uB4 = 0;
        }
        s32 s68;         // 0x68
        f32 f6C;         // 0x6C
        s32 s70;         // 0x70
        u8 pad74[4];
        s32 s78;         // 0x78
        u8 pad7C[0x10];
        u8 u8C;          // 0x8C
        s32 s90;         // 0x90
        u8 pad94[0xC];
        s32 sA0;         // 0xA0
        u8 padA4[0x10];
        u8 uB4;          // 0xB4
        s32 sB8;         // 0xB8
    } state;             // 0x68
    u8 padBC[0x168 - 0xBC];
    struct Followers { LineFollower ahead; LineFollower behind; } follow;  // 0x168
    u8 pad1D0[0x30C - 0x1D0];
};

extern "C" {

int fn_8019309C(u8* d, int car, int v) {
    u8* o = lbl_804349C0[car];
    int r = 0;
    if (o && U8(o, 0x2A4)) {
        r = 1;
        U8(o, 0x2FC) = CARID(d);
        U8(d, 0x2FD) = v;
    }
    return r;
}

int fn_801930DC(u8* d, int car) {
    u8* o = lbl_804349C0[car];
    if (o && U8(o, 0x2A4)) {
        return U8(o, 0x2FD);
    }
    return 0;
}

int fn_80193110(u8* d, int car) {
    if (U8(d, 0x2FC) == (u8)car) {
        U8(d, 0x2FC) = 0xFF;
        return 1;
    }
    return 0;
}

void fn_80193138(u8* d, int car) {
    u8* o = lbl_804349C0[car];
    if (o) {
        U8(o, 0x304) = 20;
    }
}

void fn_8019315C(u8* d, int car) {
    u8* o = lbl_804349C0[car];
    if (o) {
        S32(o, 0x300)++;
    }
}

int fn_80193184(u8* d, int car) {
    u8* o = lbl_804349C0[car];
    if (o) {
        return U8(o, 0x2FE);
    }
    return 0;
}

f32 fn_801931AC(f32 t, f32 a, f32 b, f32 len) {
    f32 k = Clamp01(1.0f - t / len);
    return a + k * (b - a);
}

f32 fn_801931EC(f32 t, f32 len) {
    f32 x = 1.0f - t / len;
    f32 lo = lbl_8055E558;
    x = 1.0f < x ? 1.0f : x;
    return x > lo ? x : lo;
}

static inline f32 Dot4_hm(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }  /* Helper name unproven */
// PROVISIONAL: original weighted projection helper name/existence unproven.
static inline void WeightedProjection(V2& result, const V2& side, const V2& direction,
                                      f32 inputX, f32 inputY) {
    result.x = side.x * inputX;
    result.y = side.y * inputX;
    result.x += direction.x * inputY;
    result.y += direction.y * inputY;
}

void fn_8019321C(V2* out, const V2* in, const u8* m) {
    V2 org;
    V2 side;
    V2 dir;
    V2 r;
    dir.x = F32(m, 0x18);
    dir.y = F32(m, 0x20);
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = F32(m, 0x24);
    org.y = F32(m, 0x2C);
    side.x = dir.y;
    side.y = -dir.x;
    f32 inputX = in->x;
    f32 inputY = in->y;
    WeightedProjection(r, side, dir, inputX, inputY);
    r.x += org.x;
    r.y += org.y;
    out->x = r.x;
    out->y = r.y;
}

void fn_8019330C(V2* out, const V2* in, const u8* m) {
    V2 org;
    V2 side;
    V2 dir;
    V2 rel;
    dir.x = F32(m, 0x18);
    dir.y = F32(m, 0x20);
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = F32(m, 0x24);
    org.y = F32(m, 0x2C);
    side.x = dir.y;
    side.y = -dir.x;
    rel.x = in->x - org.x;
    rel.y = in->y - org.y;
    const f32 xValue = Dot4_hm(rel.x, rel.y, side.x, side.y);
    const f32 yValue = Dot4_hm(rel.x, rel.y, dir.x, dir.y);
    out->y = yValue;
    out->x = xValue;
}

void fn_801933FC(u8* d, V2* v) { fn_8019330C(v, v, CAR(d) + 0x70); }

void AIDriver::vf3C(const RVec3* pt, RVec3* imp, int a, u8* other) {
    u8* d = (u8*)this;
    int isCar = 0;
    if (other && U32(other, 0x10) == 'PCAR') {
        isCar = 1;
    }
    if (isCar) {
        F32(d, 0x1F4) = F32(d, 0x26C);
        int on = 0;
        if ((lbl_8055D430 & 1) && (lbl_8055D430 & 0x20)) {
            on = 1;
        }
        if (on) {
            f32 m = PSVECDotProduct(pt, pt);
            if (m > 562500.0f) {
                s32 id = S32(other, 0x1EC);
                s32 cur = S32(d, 0x2C4);
                if (cur == id) {
                    RigidBody* rb = (RigidBody*)fn_8017960C(cur);
                    f32 s = 2000.0f + m / 5000.0f;
                    s = s > 5000.0f ? s : 5000.0f;
                    RVec3 v;
                    v.x = 500.0f;
                    v.y = s;
                    v.z = 500.0f;
                    rb->AddImpulse(1.0f, &v, imp);
                    S32(d, 0x2C4) = -1;
                } else {
                    S32(d, 0x2C4) = id;
                }
            }
        }
    }
}

int fn_80193524(u8* a, u8* b) {
    int r = 0;
    if ((f32)__fabs(PSVECDotProduct(a + 0x54, b + 0x54)) < 0.5f) {
        RVec3 d;
        d.x = F32(b, 0x60) - F32(a, 0x60);
        d.y = F32(b, 0x64) - F32(a, 0x64);
        d.z = F32(b, 0x68) - F32(a, 0x68);
        f32 s = PSVECDotProduct(&d, a + 0x54);
        r = s > -PSVECDotProduct(&d, b + 0x54);
    }
    return r;
}

void AIDriver::vf44(void) {
    u8* d = (u8*)this;
    F32(d, 0x224) = 0.0f;
    F32(d, 0x228) = 0.0f;
    F32(d, 0x22C) = lbl_8055E3C8;
}


void AIDriver::vf38(const RVec3* dir, RVec3* b, int kind, u8* other) {
    u8* d = (u8*)this;
    if (other) {
        if (U32(other, 0x10) == 'PCAR') {
            RVec3 rel;
            u8* car = CAR(d);
            rel.x = F32(other, 0x60) - F32(car, 0x60);
            rel.y = F32(other, 0x64) - F32(car, 0x64);
            rel.z = F32(other, 0x68) - F32(car, 0x68);
            if (PSVECDotProduct(&rel, CAR(d) + 0x54) > 0.0f) {
                f32 s = PSVECDotProduct(other + 0x118, other + 0x54);
                if (s > 4.4444447f) {
                    if ((f32)__fabs(PSVECDotProduct(other + 0x118, other + 0x3C) / s) > 0.176f) {
                        F32(d, 0x2A8) += 0.1f;
                    }
                }
            }
        }
        u32 t = U32(other, 0x10);
        if ((t == 'ACAR' || t == 'PCAR') && fn_80193524(CAR(d), other)) {
            F32(d, 0x2A8) += 0.1f;
        }
    }
    if (kind < 1000 && PSVECDotProduct(dir, CAR(d) + 0x88) < 0.0f) {
        RVec3 n = *dir;
        f32 m = PSVECMag(&n);
        m = 0.01f > m ? 0.01f : m;
        f32 inv = 1.0f / m;
        n.x *= inv;
        n.y *= inv;
        n.z *= inv;
        if ((f32)__fabs(PSVECDotProduct(&n, CAR(d) + 0x88)) > 0.5f) {
            f32 v = F32(d, 0x270);
            if (v < 22.222223f) {
                if (kind != 0x6D || v < 2.2222223f) {
                    if (S32(d, 0x268) != 1 || kind != 0x6D) {
                        F32(d, 0x2A0) += 2.0f;
                    }
                }
            }
        }
    }
    if (kind == 0x3EA) {
        F32(d, 0x2A0) += 2.0f;
    }
    switch (kind) {
    case 0x6D:
        U8(d, 0x2FE) = 0;
        break;
    }
}

void fn_80193CE0(u8* d);
void fn_801945F8(u8* d, const char* why);

void fn_8019386C(u8* d) { fn_80193CE0(d); }

inline void fn_80193870(u8* d) { fn_801945F8(d, "console"); }

void fn_80193878(u8* d);

// AI debug console commands: name and handler (stored as a pointer to member: this delta, vtable slot).
struct AICommand {
    const char* name;
    s32 thisDelta;
    s32 vtblSlot;
    void (*fn)(u8* d);
};

void fn_80193CD4(u8* d);

AICommand lbl_80333158[4] = {
    {"wake", 0, -1, fn_8019386C},
    {"sleep", 0, -1, fn_80193CD4},
    {"pit", 0, -1, fn_80193870},
    {"wreck", 0, -1, fn_80193878},
};

void fn_80193878(u8* d) {
    RVec3 pos;
    RVec3 at;
    RVec3 imp;
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 13349.999f;
    u8* car = CAR(d);
    imp.x = 10.0f;
    imp.y = 0.0f;
    imp.z = 0.0f;
    at.x = F32(car, 0x94) + imp.x;
    at.y = F32(car, 0x98) + imp.y;
    at.z = F32(car, 0x9C) + imp.z;
    ((RigidBody*)CAR(d))->AddImpulse(1.0f, &pos, &at);
}



}  // extern "C"

// AIDriver::AIDriver (fn_801938F4; aidriver.cpp's new AIDriver calls it).
AIDriver::AIDriver(void) {
    u8* m = ((u8*)this) + 0x168;
    F32(m, 0x68) = -999.0f;
    ((VFollow*)(m + 0x34))->SetLine(0);
    ((VFollow*)m)->SetLine(0);
    CAR(((u8*)this)) = 0;
    CARID(((u8*)this)) = -1000;
}

extern "C" {

void fn_801942F0(u8* d, int on);
void fn_8019416C(u8* d, const char* why);

void AIDriver::Start(void) {
    u8* d = (u8*)this;
    if (U8(d, 0x2A4)) {
        fn_802E30C8("AIDriver::Connect(): Car %d: already connected!", CARID(d));
        return;
    }
    U8(d, 0x2A4) = 1;
    F32(d, 0x24C) = F32(CAR(d), 0x5B0);
    fn_801942F0(d, 1);
    AIDriver::vf30();
}

void AIDriver::Stop(void) {
    u8* d = (u8*)this;
    U8(d, 0x2A4) = 0;
    u8* car = CAR(d);
    S32(car, 0x24) = S32(car, 0x28);
}

AIDriver::~AIDriver(void) {
    u8* d = (u8*)this;
    s32 id = CARID(d);
    if (id != -1000) {
        lbl_804349C0[id] = 0;
    }
    lbl_8055E550--;
}

void AIDriver::Init(void* carp, void* q) {
    u8* d = (u8*)this;
    u8* car = (u8*)carp;
    CAR(d) = car;
    S32(d, 0x214) = 2;
    U8(d, 0x2A4) = 0;
    CARID(d) = S32(car, 0x1EC);
    fn_80134CD4(CARID(d), d + 0x2AC);
    PTR(d, 0x298) = CAR(d) + 0x23AC;
    lbl_804349C0[CARID(d)] = d;
    u8* x = PTR(CAR(d), 0x270);
    PTR(d, 0x28C) = x;
    PTR(d, 0x164) = VI(x)->v18();
    if (lbl_8055E550++ == 0) {
        lbl_8055A488 = fn_80137C54(-1)[0];
        lbl_8055A48C = fn_80137C54(-1)[1];
        lbl_8055E580 = 1;
        lbl_8055E540 = fn_801769CC()->type != 0x180304;
        lbl_8055E554 = F32(PTR(PTR(d, 0x164), 0x2C), 0x8);
        lbl_8055E56C = fn_80134B58((void*)"moveout_timer_f", 1.0f);
        lbl_8055E568 = fn_80134B58((void*)"yellow_moveout_f", 1.0f);
        lbl_8055E564 = fn_80134B58((void*)"pushout_factor", 1.0f);
        lbl_8055E558 = fn_80134B58((void*)"min_temperance", 0.5f);
        fn_80134B58((void*)"moveout_factor", 1.0f);
        lbl_8055E544 = 1.0f;
        lbl_8055E548 = fn_80134B58((void*)"pass_hys_min", 5.0f);
        lbl_8055E54C = fn_80134B58((void*)"pass_hys_max", 13.0f);
        lbl_8055E55C = fn_80134B58((void*)"min_hangout", 0.993f);
        lbl_8055E560 = fn_80134B58((void*)"max_hangout", 0.999f);
        lbl_8055E570 = fn_80134B58((void*)"push_lat_sens", 1.1f);
        lbl_8055E584 = fn_80134B58((void*)"min_overheat_t", 60.0f);
        lbl_8055E588 = fn_80134B58((void*)"max_overheat_t", 240.0f);
        lbl_8055E578 = 0;
    }
    AIDriver::vf30();
}

void fn_80193CD4(u8* d) { U8(d, 0x2A5) = 1; }

void fn_80193CE0(u8* d) {
    ((VSelf*)d)->v30();
    U8(d, 0x2A5) = 0;
}

f32 fn_80193D20(void) { return fn_80129DC4(3, lbl_8055E584, lbl_8055E588); }

void fn_80195D80(u8* d, f32 t);

void AIDriver::vf30(void) {
    u8* d = (u8*)this;
    f32 t = lbl_8055E3C8;
    lbl_8055E57C = 0.0f;
    lbl_8055E574 = fn_801769B8() == 2;
    memset(d + 0x8, 0, 0x10);
    memset(d + 0x20, 0, 0x54);
    memset(d + 0x74, 0, 0x78);
    memset(d + 0xEC, 0, 0x30);
    memset(d + 0x11C, 0, 0x48);
    memset(d + 0x1D4, 0, 0x34);
    memset(d + 0x21C, 0, 0x4);
    memset(d + 0x220, 0, 0x1C);
    memset(d + 0x23C, 0, 0xC);
    memset(d + 0x2D4, 0, 0x28);
    S32(d, 0x260) = 0;
    S32(d, 0x2C4) = -1;
    F32(d, 0x2B8) = 0.0f;
    F32(d, 0x2C0) = 0.0f;
    F32(d, 0x264) = 0.0f;
    S32(d, 0x2D0) = 0;
    U8(d, 0x2A7) = 0;
    memset(d + 0x218, 0, 0x4);
    S32(d, 0x210) = 0;
    S32(d, 0x2B4) = lbl_8055E3C4;
    F32(d, 0x1D4) = -1000.0f;
    F32(d, 0x1F0) = -1000.0f;
    F32(d, 0x1E8) = -1000.0f;
    F32(d, 0x1E0) = -1000.0f;
    F32(d, 0x1E4) = -1000.0f;
    F32(d, 0x1EC) = -1.0f;
    F32(d, 0x1F4) = -1000.0f;
    F32(d, 0x1F8) = -1000.0f;
    F32(d, 0x1FC) = -1000.0f;
    F32(d, 0x204) = -1000.0f;
    F32(d, 0x200) = fn_80193D20();
    F32(d, 0x20C) = 0.0f;
    u8 on = 0;
    if ((fn_801769A8() & 0x800) && S32(CAR(d), 0x1F0) != 0x50) {
        on = 1;
    }
    U8(d, 0x2A5) = on;
    U8(d, 0x208) = 0;
    memset(d + 0x26C, 0, 0x20);
    u8* p = PTR(d, 0x28C);
    S32(d, 0x288) = (s32)VI(p)->v10();
    u8* car = CAR(d);
    f32 fullControl = 1.0f;
    f32 defaultSpeed = 4.4444447f;
    f32 clearControl = 0.0f;
    F32(d, 0x25C) = clearControl;
    F32(d, 0x144) = clearControl;
    F32(d, 0x148) = clearControl;
    F32(d, 0x14C) = fullControl;
    F32(d, 0x150) = clearControl;
    S32(d, 0x140) = 0;
    F32(d, 0x1C) = defaultSpeed;
    F32(d, 0x2BC) = 6.0f;
    u8* x = PTR(car, 0x2C0);
    if (x) {
        fn_8013B6A4(CARID(d), VI(x)->v28("speed_factor"));
    }
    S32(d, 0x29C) = GetSkillEntry(CARID(d));
    if (fn_801667F0()) {
        fn_8013B6A4(CARID(d), 1.0f);
    }
    F32(d, 0x254) = 0.0f;
    F32(d, 0x258) = 0.5f;
    F32(d, 0x2A8) = 0.0f;
    F32(d, 0x2A0) = 0.0f;
    memset(d + 0x2FC, 0, 0xC);
    U8(d, 0x74) = 0;
    s32* f = &S32(PTR(d, 0x164), 0xC);
    if (BuildMode() == kBuildRetail) {
        U8(d, 0x250) = 0;
        F32(d, 0xE8) = 0.0f;
        F32(d, 0xE0) = 0.0f;
        F32(d, 0xF0) = 0.0f;
        F32(d, 0xF4) = 0.0f;
        S32(d, 0x118) = -1;
        S32(d, 0x114) = -1;
        F32(d, 0x248) = 0.0f;
        F32(d, 0x234) = -1000.0f;
        F32(d, 0x22C) = -1000.0f;
        F32(d, 0x224) = 0.0f;
        F32(d, 0x228) = 0.0f;
        F32(d, 0x220) = 0.0f;
        F32(d, 0x244) = 0.0f;
        F32(d, 0x240) = 0.0f;
        F32(d, 0x23C) = 0.0f;
        S32(d, 0x13C) = -1;
        U8(d, 0x11C) = 0;
        F32(d, 0x120) = 0.0f;
        S32(d, 0x98) = 0;
        F32(d, 0x94) = -1000.0f;
        S32(d, 0xC0) = 0;
        F32(d, 0xBC) = 1000.0f;
        U8(d, 0x9C) = 0;
        U8(d, 0x74) = 0;
        F32(d, 0xC4) = 0.0f;
        F32(d, 0xD0) = 0.0f;
        F32(d, 0xC8) = 0.0f;
        F32(d, 0xD4) = 0.0f;
        U8(d, 0xFC) = 0;
        S32(d, 0x100) = 0;
        *f = 0;
    }
    if (S32(CAR(d), 0x1F0) == 0x50) {
        fn_801B30D0(CARID(d));
        int take = 0;
        if (!fn_801B8570(CARID(d))) {
            f32 l = lbl_8055E3C8;
            if (CalculateFrameTime() < l) {
                take = 1;
            }
        }
        if (take) {
            fn_802E30C8("aicar: new player-takeover racingline zip performed!");
            fn_801B30E0(CARID(d));
        }
    }
    F32(d, 0x1D0) = -999.0f;
    ((VFollow*)(d + 0x19C))->SetLine(0);
    ((VFollow*)(d + 0x168))->SetLine(0);
    fn_80195D80(d, t);
    S32(d, 0x268) = 6;
    U8(d, 0x2A6) = 0;
    F32(d, 0x21C) = 1.0f;
    F32(d, 0x2E0) = F32(PTR(d, 0x2C8), 0x44);
    F32(d, 0x2E4) = F32(PTR(d, 0x2C8), 0x48);
    F32(d, 0x2E8) = F32(PTR(d, 0x2C8), 0x4C);
    F32(d, 0x2EC) = F32(PTR(d, 0x2C8), 0x50);
    F32(d, 0x2F0) = F32(PTR(d, 0x2C8), 0x54);
    F32(d, 0x2F4) = F32(PTR(d, 0x2C8), 0x58);
    F32(d, 0x2F8) = F32(PTR(d, 0x2C8), 0x5C);
    PTR(d, 0x2D4) = d + 0x2E0;
    PTR(d, 0x2D8) = d + 0x2E0;
    F32(d, 0x2DC) = t;
    S32(d, 0x4) = CARID(d) * 4;
}

void fn_8019416C(u8* d, const char* why) {}

void fn_80194170(u8* d, f32 v) {
    F32(d, 0x240) = Clamp01(v);
    fn_8018ADB4(CAR(d), F32(d, 0x240));
}

static inline s32 SignBit(f32 x) { return *(s32*)&x & 0x80000000; }
static inline f32 ClampS(f32 x, f32 lo, f32 hi) {
    x = hi < x ? hi : x;
    return x > lo ? x : lo;
}
void fn_801941A8(u8* d, f32 v) {
    f32 dv = ClampS(v - F32(d, 0x23C), -0.2f, 0.2f);
    F32(d, 0x23C) += dv;
    if (F32(d, 0x248) < 2.0f && SignBit(F32(CAR(d), 0x25F0)) != SignBit(F32(d, 0x23C))) {
        F32(d, 0x248) += 0.1f;
    }
    f32 g = Clamp01(F32(d, 0x248));
    F32(d, 0x23C) = F32(d, 0x23C) * (1.0f - g);
    F32(d, 0x23C) = ClampS(F32(d, 0x23C), -1.0f, 1.0f);
    fn_8018ADAC(CAR(d), F32(d, 0x23C));
}

void fn_801942B8(u8* d, f32 v) {
    F32(d, 0x244) = Clamp01(v);
    fn_8018ADBC(CAR(d), F32(d, 0x244));
}

void fn_801942F0(u8* d, int on) {
    if ((S32(d, 0x2D0) & 0x20) || on) {
        S32(CAR(d), 0x267C) = 1;
    } else {
        S32(CAR(d), 0x267C) = 0;
    }
}

/* Helper name unproven: dt < 1.5f as a by-value test; the boundary is needed (in place: fn_80194324 98.17 -> 96.18) */
static inline int ShortStep(f32 dt) {
    return dt < 1.5f;
}

// PROVISIONAL: named negative coordinate owns the real unary result; original scope unproven.
static inline f32 Cross2(f32 ax, f32 ay, f32 bx, f32 by) { f32 negativeX=-ax; return ay*bx + negativeX*by; }

// PROVISIONAL: real previous/current geometry inputs and borrowed previous Y; original API unproven.
// PROVISIONAL: original previous-projection borrow/local scope unproven.
static inline f32 PreviousRecoveryProjection(f32 ax, f32 ay, f32 bx, const f32& by) {
    f32 previousOffsetY = by;
    f32 negativeX = -ax;
    return ay*bx + negativeX*previousOffsetY;
}
// PROVISIONAL: original actual-follower field accessor/name/ownership unproven.
static inline f32 CurrentRecoveryDirectionX(const LineFollower& follower) {
    return follower.dir.x;
}

// PROVISIONAL: original two-result blend ownership/names unproven.
static inline f32 RecoveryCrossBlend(f32 px, const f32& py, f32 cy, const f32& qx, const f32& qy, f32 dx, f32 negativeX, f32 dy, f32 t) {
    f32 currentCross = cy*dx + negativeX*dy;
    f32 previousCross = PreviousRecoveryProjection(px,py,qx,qy);
    return Lerp(previousCross, currentCross, t);
}
void fn_80194324(u8* d) {
    if (IsLoadingActive()) {
        S32(d, 0x2D0) |= 0x10;
    }
    int ok = 1;
    f32 lim = 60.0f;
    f32 lo = 8.0f;
    if (!(S32(d, 0x2D0) & 0x10)) {
        ok = F32(CAR(d), 0x25D4) > 6.6666665f;
        if (ok) {
            f32 dt = F32(d, 0x26C) - F32(d, 0x1D0);
            f32 v;
            if (ShortStep(dt)) {
                f32 fraction = dt / 1.5f;
                v = RecoveryCrossBlend(F32(d, 0x178), F32(d, 0x17C), F32(d, 0x1B0), F32(d, 0x180), F32(d, 0x184), F32(d, 0x1B4), -CurrentRecoveryDirectionX(*(const LineFollower*)(d + 0x19C)), F32(d, 0x1B8), fraction);
            } else {
                // PROVISIONAL: original current right-Y input ownership unproven.
                f32 currentRightY = F32(d, 0x1B8);
                v = Cross2(F32(d, 0x1AC), F32(d, 0x1B0), F32(d, 0x1B4), currentRightY);
            }
            ok = (f32)__fabs(v) < lim;
        }
        if (!ok && F32(d, 0x1D8) >= lo) {
            void* w = fn_801B83A0();
            ((VMode*)w)->vAC(CARID(d));
            F32(d, 0x1D8) = 0.0f;
        }
    }
    if (!ok) {
        F32(d, 0x1D8) += 4.2375712f;
    } else {
        f32 v = F32(d, 0x1D8) - 4.2375712f;
        F32(d, 0x1D8) = v > 0.0f ? v : 0.0f;
    }
}

void fn_801945F8(u8* d, const char* why);
void fn_80193CD4(u8* d);

void fn_801944C0(u8* d) {
    u8* s = PTR(d, 0x288);
    u8 w = U8(s, 0x28);
    U8(d, 0x2A6) = w;
    if (w) {
        if (F32(d, 0x1EC) < 0.0f) {
            F32(d, 0x1EC) = F32(d, 0x26C);
        }
        switch (lbl_8055E540) {
        case 2:
            fn_8018AF04(CAR(d));
            break;
        case 1:
            if (!(S32(d, 0x2D0) & 0x200)) {
                fn_801945F8(d, "disabled");
            }
            break;
        case 0:
            fn_80193CD4(d);
            break;
        }
        u8* p = PTR(d, 0x28C);
        VI(p)->v30(-1);
    } else {
        F32(d, 0x1EC) = -1.0f;
    }
}


void fn_80194590(u8* d) {
    if (S32(d, 0x260) == 0) {
        s32 k = 1;
        S32(d, 0x260) = 1;
        if (S32(d, 0x18) == 1) {
            k = -1;
        }
        F32(d, 0x264) = (f32)k * (F32(d, 0x284) + lbl_8055A488 / 2.0f);
    }
}

void fn_801945F8(u8* d, const char* why) {
    if (S32(CAR(d), 0x1F0) == 0x50) {
        if (S32(PTR(d, 0x288), 0x24) == 3) {
            fn_80194590(d);
        }
    } else {
        fn_80194590(d);
    }
}

static inline f32 Blend(u8* d, u8* a, u8* b, int o) {
    return LerpT(Clamp01((F32(d, 0x26C) - F32(d, 0x2DC)) / F32(b, 0x0)), F32(a, o), F32(b, o));
}

void fn_80194624(u8* d) {
    u8* e = (u8*)((AIExceptions*)(PTR(d, 0x2C8) + 0x40))->Find(F32(d, 0x280));
    if (e != PTR(d, 0x2D8)) {
        PTR(d, 0x2D4) = PTR(d, 0x2D8);
        PTR(d, 0x2D8) = e;
        F32(d, 0x2DC) = F32(d, 0x26C);
    }
    F32(d, 0x2E8) = Blend(d, PTR(d, 0x2D4), PTR(d, 0x2D8), 0x8);
    F32(d, 0x2E4) = Blend(d, PTR(d, 0x2D4), PTR(d, 0x2D8), 0x4);
    F32(d, 0x2EC) = Blend(d, PTR(d, 0x2D4), PTR(d, 0x2D8), 0xC);
    F32(d, 0x2F0) = Blend(d, PTR(d, 0x2D4), PTR(d, 0x2D8), 0x10);
    F32(d, 0x2F4) = Blend(d, PTR(d, 0x2D4), PTR(d, 0x2D8), 0x14);
}

void fn_801958D8(u8* d);
void fn_80195F6C(u8* d);

void fn_80194844(u8* d) {
    fn_801958D8(d);
    U8(d, 0x250) = 0;
    F32(d, 0x270) = F32(CAR(d), 0x25D4);
    F32(d, 0x26C) = lbl_8055E3C8;
    fn_80195F6C(d);
    fn_80194624(d);
    U8(d, 0x14) = 0;
    F32(d, 0x8) = 0.0f;
}


f32 fn_801673A4(int i, f32* wander);

// Target lateral offset: the lane blend (plus the wander), scaled by the throttle response, pushed back when
// the car is over the lane edge and finally clamped to the track width.
static inline void LaneLimits(f32* limits, f32 width, f32 position) {
    limits[1] = width-position;
    limits[0] = -width-position;
}

static inline f32 AbsF(f32 v) { double a = __fabs(v); return a; }

f32 fn_801948B0(u8* d, f32 t, int steer) {
    f32 wander;
    f32 out = 0.0f;
    F32(d, 0x220) = LerpT(Clamp01((F32(d, 0x26C) - F32(d, 0x22C)) / F32(d, 0x230)), F32(d, 0x228), F32(d, 0x224));
    f32 k = fn_801673A4(CARID(d), &wander);
    F32(d, 0x220) = F32(d, 0x220) + k * (wander - F32(d, 0x220));
    f32 slow = lbl_8055E544 * (5.0f * lbl_8055A488 * F32(d, 0x2E4));
    f32 fast = 1.5f * lbl_8055A488 * lbl_8055E568;
    f32 resp = fn_801931EC(t, F32(d, 0x2CC));
    int calm = S32(d, 0x268) == 0 || S32(d, 0x268) == 3;
    f32 gain = calm ? resp * slow : resp * fast;
    f32 push = 0.0f;
    if (steer && U8(d, 0x14)) {
        f32 x = F32(d, 0x8);
        f32 over = gain / 2.0f + AbsF(x) - F32(d, 0x274);
        over = over > 0.0f ? over : 0.0f;
        f32 sign = x > 0.0f ? 1.0f : -1.0f;
        push = -sign * over;
    }
    f32 bias = F32(d, 0x144);
    f32 lim[2] = {0};
    out += push + F32(d, 0x220) * gain;
    out += bias * F32(d, 0x2E8);
    if (steer) {
        if ((f32)__fabs(F32(d, 0x278)) < 2.0f + F32(d, 0x284)) {
            LaneLimits(lim, F32(d, 0x274), F32(d, 0x8));
            f32 r = lim[1] < out ? lim[1] : out;
            out = r > lim[0] ? r : lim[0];
        } else {
            out = 0.0f;
        }
    }
    F32(d, 0x238) = out;
    return F32(d, 0x238);
}

static inline V2 LerpXY(const RVec3* a, const RVec3* b, f32 t) {
    V2 r;
    f32 dy = b->y - a->y;
    f32 dx = b->x - a->x;
    r.y = a->y + t * dy;
    r.x = a->x + t * dx;
    return r;
}

void fn_80194AF4(u8* d, RVec3* out, RVec3* a, RVec3* b, f32 t) {
    V2 c = LerpXY(a, b, t);
    out->x = c.x;
    out->y = c.y;
    out->z = a->z + t * (b->z - a->z);
}

f32 fn_80194B60(f32 a, f32 b, f32 p, f32 x) {
    f32 s;
    x = (f32)fmod(x, p);
    if (x > p / 2.0f) {
        x = p - x;
    }
    f32 t = x / (p / 2.0f);
    if (t < -1.0f) {
        s = -1.0f;
    } else if (t > 1.0f) {
        s = 1.0f;
    } else if (t > 0.0f) {
        s = -2.0f * t * t * t + 3.0f * t * t;
    } else {
        s = -2.0f * t * t * t - 3.0f * t * t;
    }
    return a + s * (b - a);
}

// Another racer, as seen through its controller (GetDeityCarByIndex).
class AIRacer {
public:
    virtual void v08(void);
    virtual void v0C(void);
    virtual u8* State(void);  // 0x10
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual u8* Car(void);    // 0x20
};

// The car's control sink (d + 0x28C): takes the steering target, speed and flags.
class AISink {
public:
    virtual void v08(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(u8* steer, u8* speed, u8* flags);  // 0x28, same arguments as Drive; name unknown
    virtual void Drive(u8* steer, u8* speed, u8* flags);  // 0x2C
};

extern "C" {
AIRacer* GetDeityCarByIndex(int car);
f32 fn_80134C1C(void);
f32 fn_801B3064(void);
f32 fn_80139048(void);
f32 PSVECDistance(const u8* a, const u8* b);
class LineFollower;
void fn_80135B9C(LineFollower* f, f32 dist, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl);

void fn_80194FD0(u8* d, u8* out, f32 t);
f32 fn_80194F70(const RVec3* n, const RVec3* a, const RVec3* b);
}

// Fills the drive targets: steering point, then the target speed (start ramp, following the leader of the
// group or drafting the first free car), a per-car wobble, and finally hands it all to the control sink.
// The drive targets passed to the control sink.
struct AITarget {
    f32 x;      // offset 0x0
    f32 y;      // offset 0x4
    f32 speed;  // offset 0x8
    f32 k;      // offset 0xC
};


void fn_80194C4C(u8* d, u8* out, f32 t) {
    AITarget* o = (AITarget*)out;
    fn_80194FD0(d, out, t);
    u8* g = PTR(d, 0x288);
    f32 w = F32(g, 0x34);
    F32(out, 0x0) = F32(out, 0x0) + F32(d, 0x58) * w;
    F32(out, 0x4) = F32(out, 0x4) + F32(d, 0x5C) * w;
    f32 speed = fn_80134C1C();
    if (fn_801769A8() & 0x400) {
        f32 now = lbl_8055E3C8;
        f32 k = Clamp01(Unlerp(now - fn_801B3064(), 0.0f, 7.0f));
        speed = Lerp(0.0f, speed, k);
    }
    if (S32(g, 0x30) == 0) {
        o->speed = speed;
        for (int i = 0; i < fn_801B2F24(); i++) {
            u8* me;
            AIRacer* r = GetDeityCarByIndex(i);
            if (i == CARID(d)) {
                continue;
            }
            if (S32(r->State(), 0x30) == 0) {
                me = CAR(d);
                u8* other = r->Car();
                o->speed = o->speed + fn_80194F70((RVec3*)(CAR(d) + 0x54), (RVec3*)(other + 0x60), (RVec3*)(me + 0x60));
                break;
            }
        }
    } else {
        f32 gap = 0.61f + (lbl_8055A48C + fn_80139048());
        f32 dist = PSVECDistance(PTR(g, 0x30) + 0x60, CAR(d) + 0x60);
        if (dist > gap) {
            f32 k = Clamp01((dist - gap) / (2.0f * gap - gap));
            o->speed = speed + k * ((4.4444447f + speed) - speed);
        } else {
            f32 lo = speed - 4.4444447f;
            lo = 0.0f > lo ? 0.0f : lo;
            f32 k = Clamp01((dist - (0.61f + lbl_8055A48C)) / (gap - (0.61f + lbl_8055A48C)));
            o->speed = lo + k * (speed - lo);
        }
    }
    o->speed = o->speed + fn_80194B60(-0.8888889f, 0.8888889f, 5.0f, F32(d, 0x26C) + 1.72f * CARID(d));
    o->k = 0.7f;
    if (S32(CAR(d), 0x2610) == 0) {
        o->speed = 0.0f;
        S32(d, 0x2D0) |= 0x10;
    }
    ((AISink*)PTR(d, 0x28C))->Drive(out, (u8*)&o->speed, d + 0x2D0);
    S32(d, 0x2D0) |= 0x826;
}

f32 fn_80194F70(const RVec3* n, const RVec3* a, const RVec3* b) {
    RVec3 v;
    v.x = a->x - b->x;
    v.y = a->y - b->y;
    v.z = a->z - b->z;
    return PSVECDotProduct(n, &v);
}

// DeityBlob::v2C's inline default (deity.h); retail emits it here, after fn_80194F70, not right after its virtual
// caller fn_80194C4C as our compiler would, so it stays a stand-in under the member's name (order unexplained).
void v2C__9DeityBlobFPvPvPl(u8* d) {}

f32 fn_80194FC8(u8* d) { return fn_8013B744(CARID(d)); }

}  // extern "C"

extern u32 lbl_8055D430;  // debug flags
f32 fn_801931AC(f32 t, f32 a, f32 b, f32 len);
f32 fn_801948B0(u8* d, f32 t, int steer);
f32 fn_80194FC8(u8* d);
u8* fn_8017960C(s32 car);
extern "C" void fn_80137788(Pair* p, int car, V2* out);

static inline V2 LerpV2(const V2& a, const V2& b, f32 t) {
    V2 r;
    r.x = Lerp(a.x, b.x, t);
    f32 fromY = a.y;
    r.y = Lerp(fromY, b.y, t);
    return r;
}

// Where the AI's line is `ahead` metres on: while it is switching lines (old 0x168, new 0x19C) the two
// are blended over the switch length.
static inline void LineAhead(u8* d, f32 ahead, V2* pos, f32* speed, f32* height) {
    f32 at = F32(d, 0x26C);
    int blend = at - F32(d, 0x1D0) < 1.5f;
    if (blend) {
        ILPos a;
        ILPos b;
        V2 pa;
        V2 pb;
        V2 da;
        V2 db;
        f32 sa;
        f32 sb;
        fn_80135B9C((LineFollower*)(d + 0x168), ahead, &pa, &da, &sa, &a);
        fn_80135B9C((LineFollower*)(d + 0x19C), ahead, &pb, &db, &sb, &b);
        if (speed) {
            *speed = sa + ((at - F32(d, 0x1D0)) / 1.5f) * (sb - sa);
        }
        if (pos) {
            *pos = LerpV2(pa, pb, (at - F32(d, 0x1D0)) / 1.5f);
        }
        if (height) {
            f32 ha = Lerp(a.seg->height, a.seg->next->height, a.t);
            f32 hb = Lerp(b.seg->height, b.seg->next->height, b.t);
            *height = ha + ((at - F32(d, 0x1D0)) / 1.5f) * (hb - ha);
        }
    } else if (height) {
        ILPos b;
        fn_80135B9C((LineFollower*)(d + 0x19C), ahead, pos, 0, speed, &b);
        *height = Lerp(b.seg->height, b.seg->next->height, b.t);
    } else {
        fn_80135B9C((LineFollower*)(d + 0x19C), ahead, pos, 0, speed, 0);
    }
}

static inline f32 Clamp01F(f32 v) {
    f32 t = 1.0f < v ? 1.0f : v;
    return t > 0.0f ? t : 0.0f;
}

extern "C" {

// The AI's driving target: how far ahead to look (from the line's curvature speed), the line point and
// speed there, ramp-ups after a start or restart, the steering offset, and (debug) chasing the car ahead.
// PROVISIONAL real initial line-curvature query; shared ABI unchanged.
// PROVISIONAL-AICAR-LINE-QUERY-OWNERS: real driver/parameter inputs and line-position query.
// The position is constructed before its distance expression is evaluated.
// Original helper APIs, boundaries, constness, and local ownership are unproven.
// GENUINE_DEBT: all inherited raw-layout, type, scope, and helper debt is retained.
// PROVISIONAL: real readonly line-position query for its following endpoint.
static inline f32 NextPositionCurvature(const ILPos* position) {
    return position->seg->next->unk24;
}

static inline f32 InitialLineCurvature(u8* d, u8* prm) {
    ILPos point;
    fn_80135B9C((LineFollower*)PTR(d, 0x164), F32(prm, 0x70) + F32(prm, 0x6C) * F32(d, 0x270), 0, 0, 0, &point);
    return Lerp(point.seg->unk24, NextPositionCurvature(&point), point.t);
}
// PROVISIONAL: real readonly follower-resource query of its fourth span value.
static inline f32 FollowerResourceSpan3(const LineFollower* follower) {
    return follower->line->len[3];
}

// PROVISIONAL: target-speed output and clamped first lookahead distance.
static inline f32 InitialTargetDistance(u8* d, u8* out) {
    u8* prm = PTR(d, 0x2C8);
    f32 curvature = InitialLineCurvature(d, prm);
    F32(out, 0xC) = F32(d, 0x2F0) * fn_801931AC(curvature, F32(prm, 0x60),
                                                 F32(prm, 0x64), FollowerResourceSpan3((LineFollower*)PTR(d, 0x164)));
    f32 ahead = F32(out, 0xC) * F32(d, 0x270);
    ahead = F32(PTR(d, 0x2C8), 0x68) > ahead ? F32(PTR(d, 0x2C8), 0x68) : ahead;
    return ahead;
}
// PROVISIONAL actual non-blending position/speed/height query.
// PROVISIONAL: readonly position owns its real following height endpoint query.
static inline f32 NextPositionHeight(const ILPos* position) {
    return position->seg->next->height;
}

static inline void QueryLineHeight(LineFollower* follower, f32 ahead, V2* pos, f32* speed, f32* height) {
    ILPos point;
    fn_80135B9C(follower, ahead, pos, 0, speed, &point);
    *height = Lerp(point.seg->height, NextPositionHeight(&point), point.t);
}

// PROVISIONAL local call-site boundary; other callers retain existing helper.
// PROVISIONAL: complete sampled position owns its real time normalization.
// Existing AiRamp and per-component Lerp preserve the ordered F32 operations.
// Original helper name and boundary are unproven; external ABI is unchanged.
static inline V2 SampledTransitionPosition(const V2& a, const V2& b, f32 at, f32 start) {
    return V2C(Lerp(a.x, b.x, AiRamp(at, start, 1.5f)),
               Lerp(a.y, b.y, AiRamp(at, start, 1.5f)));
}

// PROVISIONAL: complete interpolation borrows its actual current speed sample.
// Both uses read the same query-produced slot before the final output store.
// Original helper name and scalar input ownership remain unproven.
static inline f32 InterpolateSampledSpeed(const f32& current, f32 next, f32 fraction) {
    return current + fraction * (next - current);
}

// PROVISIONAL: two real line samples and their actual conditional speed result.
static inline void QueryTransitionTargets(u8* d, f32 ahead, f32 at,
                                       V2* pa, V2* da, ILPos* a,
                                       V2* pb, V2* db, ILPos* b, f32* speed, V2* pos) {
    f32 speedValues[2];
    fn_80135B9C((LineFollower*)(d + 0x168), ahead, pa, da, &speedValues[0], a);
    fn_80135B9C((LineFollower*)(d + 0x19C), ahead, pb, db, &speedValues[1], b);
    if (speed) {
        *speed = InterpolateSampledSpeed(speedValues[0], speedValues[1], AiRamp(at, F32(d, 0x1D0), 1.5f));
    }
    if (pos) {
        *pos = SampledTransitionPosition(*pa, *pb, at, F32(d, 0x1D0));
    }
}

static inline void TargetLineAhead(u8* d, f32 ahead, V2* pos, f32* speed, f32* height) {
    f32 at = F32(d, 0x26C);
    int blend = at - F32(d, 0x1D0) < 1.5f;
    if (blend) {
        ILPos a;
        ILPos b;
        V2 pa;
        V2 pb;
        V2 da;
        V2 db;
        QueryTransitionTargets(d, ahead, at, &pa, &da, &a, &pb, &db, &b, speed, pos);
        if (height) {
            // Same complete new-sample/old-sample blend as exact fn_80195654.
            // Original helper boundaries and local names remain unproven.
            f32 k = AiRamp(at, F32(d, 0x1D0), 1.5f);
            IdealPoint* newPoint = b.seg;
            IdealPoint* oldPoint = a.seg;
            IdealPoint* newNext = newPoint->next;
            f32 newHeight = Lerp(newPoint->height, newNext->height, b.t);
            f32 oldHeight = Lerp(oldPoint->height, NextPositionHeight(&a), a.t);
            *height = Lerp(oldHeight, newHeight, k);
        }
    } else if (height) {
        QueryLineHeight((LineFollower*)(d + 0x19C), ahead, pos, speed, height);
    } else {
        fn_80135B9C((LineFollower*)(d + 0x19C), ahead, pos, 0, speed, 0);
    }
}
// PROVISIONAL: complete real relative-position query and used forward value.
static inline f32 RelativeForwardDistance(Pair* pair, int car) {
    V2 rel;
    fn_80137788(pair, car, &rel);
    return rel.y;
}

// PROVISIONAL: complete real debug chase-target update.
static inline void ChaseLineTargets(u8* d, u8* out) {
    s32 lead = S32(d, 0x2C4);
    if (lead != -1) {
        Pair* pr = lbl_8055E0D0->Rec(S32(d, 0x290))->table[lead];
        if (pr->dist2 < 2500.0f) {
            u8* car = fn_8017960C(lead);
            f32 forward = RelativeForwardDistance(pr, S32(d, 0x290));
            if (forward > 0.0f) {
                F32(out, 0x0) = F32(car, 0x60);
                F32(out, 0x4) = F32(car, 0x68);
                F32(out, 0x8) = AiAdd(22.222223f, F32(car, 0x25CC));
            } else {
                f32 v = F32(car, 0x25CC) - 4.4444447f;
                F32(out, 0x8) = v > 4.4444447f ? v : 4.4444447f;
            }
        }
    }
}

void fn_80194FD0(u8* d, u8* out, f32 t) {
    f32 ahead = InitialTargetDistance(d, out);
    TargetLineAhead(d, ahead, (V2*)out, (f32*)(out + 0x8), (f32*)(d + 0x8));
    F32(d, 0xC) = F32(out, 0x0);
    F32(d, 0x10) = F32(out, 0x4);
    U8(d, 0x14) = 1;
    TargetLineAhead(d, 0.65f * ahead, 0, (f32*)(out + 0x8), 0);
    F32(out, 0x8) = F32(out, 0x8) * fn_80194FC8(d);
    if (U8(d, 0x2A6)) {
        f32 k = Clamp01F(InvLerp(F32(d, 0x1EC), F32(d, 0x1EC) + 10.0f, F32(d, 0x26C)));
        F32(out, 0x8) = F32(out, 0x8) * Lerp(1.0f, 0.8f, Lerp(0.0f, 1.0f, k));
    }
    f32 side = fn_801948B0(d, t, 0);
    F32(out, 0x0) += F32(d, 0x58) * side;
    F32(out, 0x4) = F32(out, 0x4) + F32(d, 0x5C) * side;
    if (S32(d, 0x268) == 3) {
        f32 k = Clamp01F(InvLerp(F32(d, 0x1DC), F32(d, 0x1DC) + 12.0f, F32(d, 0x26C)));
        F32(out, 0x8) = F32(out, 0x8) * Lerp(1.0f, 0.7f, k);
    }
    int chase = (lbl_8055D430 & 1) && (lbl_8055D430 & 0x20);
    if (chase) {
        ChaseLineTargets(d, out);
    }
    ((AISink*)PTR(d, 0x28C))->v28(out, out + 0x8, d + 0x2D0);
}

void fn_801955F0(u8* d, u8* out, f32 t) {
    fn_80194FD0(d, out, t);
    f32 k = F32(d, 0x2B8);
    F32(out, 0x0) = F32(out, 0x0) + F32(d, 0x58) * k;
    F32(out, 0x4) = F32(out, 0x4) + F32(d, 0x5C) * k;
}

void fn_801971AC(u8* d, V2* io);
void fn_801981A0(u8* d, u8* out);
void fn_8019743C(u8* d, u8* out);
void fn_80197BD0(u8* d, u8* out);
void fn_8019724C(u8* d, V2* io);

// A 2D point copied as words (array member; precip's PVec2 has float fields, so this one has its own name).
struct WordVec2 {
    f32 v[2];
};

struct Pos4 {
    WordVec2 p;
    f32 c;
    f32 d;
};

void fn_80195654(u8* d, u8* out) {
    S32(d, 0x2D0) = 0;
    f32 dt = F32(d, 0x26C) - F32(d, 0x1D0);
    f32 t;
    bool blend = dt < 1.5f;
    if (blend) {
        f32 k = dt / 1.5f;
        u8* a = PTR(d, 0x1A0);
        u8* b = PTR(d, 0x16C);
        u8* an = PTR(a, 0x14);
        u8* bn = PTR(b, 0x14);
        f32 va = Lerp(F32(a, 0x24), F32(an, 0x24), F32(d, 0x1A4));
        f32 vb = Lerp(F32(b, 0x24), F32(bn, 0x24), F32(d, 0x170));
        t = Lerp(vb, va, k);
    } else {
        u8* a = PTR(d, 0x1A0);
        t = Lerp(F32(a, 0x24), F32(PTR(a, 0x14), 0x24), F32(d, 0x1A4));
    }
    if (S32(d, 0x268) == 1) {
        fn_80194C4C(d, out, t);
    } else {
        fn_80194FD0(d, out, t);
        if (F32(d, 0x26C) - F32(d, 0x1E4) < F32(d, 0x2BC)) {
            Pos4 tmp;
            tmp.p = *(WordVec2*)out;
            tmp.c = F32(out, 0x8);
            tmp.d = F32(out, 0xC);
            fn_801955F0(d, (u8*)&tmp, t);
            f32 k = (F32(d, 0x26C) - F32(d, 0x1E4)) / F32(d, 0x2BC);
            fn_80194AF4(d, (RVec3*)out, (RVec3*)&tmp, (RVec3*)out, k * k);
        }
    }
    fn_801971AC(d, (V2*)out);
    F32(d, 0x1C) = F32(out, 0x8);
    fn_801981A0(d, out);
    fn_8019743C(d, out);
    fn_80197BD0(d, out);
    fn_8019724C(d, (V2*)out);
    if (fn_80167544(CARID(d))) {
        S32(d, 0x2D0) |= 0x50;
    }
}

void fn_80195830(u8* d) {
    fn_80195654(d, d + 0x20);
    fn_801933FC(d, (V2*)(d + 0x20));
    f32 x = F32(d, 0x20);
    f32 y = F32(d, 0x24);
    F32(d, 0x40) = x;
    F32(d, 0x44) = y;
    f32 l = (f32)sqrt(x * x + y * y);
    l = 0.01f > l ? 0.01f : l;
    f32 inv = 1.0f / l;
    F32(d, 0x40) = F32(d, 0x40) * inv;
    F32(d, 0x44) = F32(d, 0x44) * inv;
}

void fn_801958C4(u8* d) { F32(d, 0x248) *= 0.9409f; }

void fn_801958D8(u8* d) {
    u8* s = PTR(d, 0x288);
    s32 old = S32(d, 0x268);
    s32 n = S32(s, 0x24);
    if (old == n) {
        return;
    }
    switch (n) {
    case 0:
        F32(d, 0x1E4) = F32(d, 0x26C);
        F32(d, 0x2B8) = F32(s, 0x34);
        S32(d, 0x260) = 0;
        break;
    case 1:
        F32(d, 0x1E8) = -1000.0f;
        break;
    case 3:
    {
        f32 v = F32(d, 0x278);
        F32(d, 0x1DC) = F32(d, 0x26C);
        F32(d, 0x2C0) = v > 0.0f ? 1.0f : -1.0f;
    }
        break;
    default:
        fn_802E317C("AIDriver: Unrecognized flag %d", old);
        break;
    }
    S32(d, 0x268) = n;
}

void fn_80195B28(u8* d, f32 v);
void fn_801961F8(u8* d, const char* why);

void fn_801959AC(u8* d) {
    if (U8(d, 0x2A7) && S32(CAR(d), 0x2620) > 0) {
        U8(d, 0x2A7) = 0;
        fn_8018A174(CAR(d));
    }
    if (!((f32)__fabs(F32(CAR(d), 0x2690)) <= __float_epsilon[0])) {
        fn_801961F8(d, "i am damaged");
    }
    fn_80195B28(d, 0.0f);
    fn_801942F0(d, F32(d, 0x26C) - F32(d, 0x1F4) > 1.0f);
    switch (S32(d, 0x260)) {
    case 1:
    {
        f32 off = F32(d, 0x264);
        if ((f32)__fabs(F32(d, 0x278) - off) < 0.61f) {
            S32(d, 0x260) = 2;
        }
        break;
    }
    case 2:
        if (F32(d, 0x270) < 0.44444445f) {
            fn_80193CD4(d);
        }
        break;
    }
    if ((f32)__fabs(F32(d, 0x278)) > 1.0f + F32(d, 0x284) && !(S32(d, 0x2D0) & 8)) {
        fn_8019416C(d, "offroad");
    }
    int z = S32(CAR(d), 0x2620) == 0;
    if (z && !U8(d, 0x208)) {
        F32(d, 0x204) = F32(d, 0x26C);
    }
    U8(d, 0x208) = z;
}


struct LaneWander {
    u8 pad0[0x220];
    f32 cur;    // offset 0x220
    f32 tgt;    // offset 0x224
    f32 start;  // offset 0x228
    f32 t0;     // offset 0x22C
    f32 dur;    // offset 0x230
    f32 next;   // offset 0x234
    u8 pad238[0x268 - 0x238];
    s32 mode;   // offset 0x268
    f32 now;    // offset 0x26C
};


void fn_80195B28(u8* d, f32 v) {
    static f32 lbl_80333308[9] = {5.0f, 15.0f, 4.0f, 1.0f, 1.5f, 0.9f, 0.3f, 0.8f, 0.4f};
    LaneWander* w = (LaneWander*)d;
    if (!(w->next < w->now) && v == 0.0f) {
        return;
    }
    bool on = fn_801769CC()->type != 0x180201;
    if (on) {
        int one = w->mode == 1;
        f32* tbl;
        if (one) {
            tbl = lbl_80333308 + 3;
        } else {
            tbl = lbl_80333308;
        }
        w->t0 = w->now;
        w->next = fn_80129DC4(3, tbl[0], tbl[1]);
        if (!one) {
            w->next *= lbl_8055E56C;
        }
        f32 current = w->cur;
        f32 next = w->next;
        f32 now = w->now;
        next += now;
        w->start = current;
        w->next = next;
        w->dur = tbl[2];
        if (one) {
            w->tgt = fn_80129DC4(3, -0.5f, 0.5f);
        } else {
            w->tgt = fn_80129DC4(3, -1.0f, 1.0f);
        }
        if (v != 0.0f) {
            w->tgt = (v > 0.0f ? 1.0f : -1.0f) * AbsF(w->tgt);
        }
    } else {
        f32 t = w->now;
        f32 z = 0.0f;
        w->next = t;
        w->start = z;
        w->tgt = z;
        w->t0 = t;
        w->dur = t;
    }
}

void fn_80195CA8(u8* d) {
    if (!(S32(d, 0x4) & 0x7F)) {
        fn_80194324(d);
        fn_801944C0(d);
    }
    if (F32(d, 0x270) < 6.6666665f && F32(d, 0x2A0) > 100.0f) {
        F32(d, 0x2A0) = -200.0f;
        if (S32(d, 0x260) == 0) {
            s32 m = S32(d, 0x210);
            if (m != 1) {
                if (S32(d, 0x214) == 2) {
                    S32(d, 0x214) = m;
                    S32(d, 0x210) = 1;
                } else {
                    S32(d, 0x210) = 1;
                }
                F32(d, 0x218) = F32(d, 0x26C);
            }
        } else {
            S32(d, 0x260) = 2;
        }
    } else {
        F32(d, 0x2A0) *= 0.984064f;
    }
    S32(d, 0x4)++;
}

}  // extern "C"

// Where the car is on the race line (copied whole into the AI state each frame).
struct LinePos {
    f32 pos[3];  // offset 0x0
    u32 w[6];    // offset 0xC
    u8 flag;   // offset 0x24
    u8* seg;   // offset 0x28
    u32 w2C;   // offset 0x2C
};

class VPosSrc {
public:
    virtual void s08(void);
    virtual void s0C(void);
    virtual void s10(void);
    virtual void s14(void);
    virtual void s18(void);
    virtual u8* Pos(void);  // 0x1C
};


extern "C" {
u32 fn_801388F4(u32 a);

// Tracks the car's race-line position; re-aims the line follower at most every 1.5 s.
// True when the driver had a line segment and the car has moved onto a different one.
static inline bool SegChanged(u8* d, u8* seg) { return PTR(d, 0x1C8) && PTR(d, 0x1C8) != seg; }

void fn_80195D80(u8* d, f32 t) {
    u8* pos = ((VPosSrc*)PTR(d, 0x28C))->Pos();
    F32(d, 0x2CC) = F32(PTR(pos, 0x2C), 0x14);
    U32(d, 0x2C8) = U32(PTR(pos, 0x2C), 0x28);
    U32(d, 0x18) = fn_801388F4(U32(pos, 0x4));
    u8* car = CAR(d);
    bool changed = SegChanged(d, PTR(pos, 0x2C));
    if (changed) {
        *(LinePos*)(d + 0x16C) = *(LinePos*)(d + 0x1A0);
        F32(d, 0x1D0) = lbl_8055E3C8;
    }
    *(LinePos*)(d + 0x1A0) = *(LinePos*)(pos + 0x4);
    bool recent = t - F32(d, 0x1D0) < 1.5f;
    if (recent) {
        f32 s = F32(car, 0x5BC);
        RVec3 p;
        p.x = F32(car, 0x94) + F32(car, 0x54) * s;
        p.y = F32(car, 0x98) + F32(car, 0x58) * s;
        p.z = F32(car, 0x9C) + F32(car, 0x5C) * s;
        V2 q;
        q.x = p.x;
        q.y = p.z;
        ((LineFollower*)(d + 0x168))->Update(&q);
    }
}


// Re-anchors the AI on the ideal line: lane half-width and margin, track limits, the look-ahead point and
// the line direction there.
// Squared length (name unproven): retail evaluates the squares inside an inline, which is what orders them
// against the caller's other float work.
static inline f32 MagSq(const V2& v) { return v.x * v.x + v.y * v.y; }

void fn_80195F6C(u8* d) {
    if (U8(d, 0x2A5)) {
        return;
    }
    ILPos prev = *(ILPos*)(PTR(d, 0x164) + 0x4);
    fn_80195D80(d, F32(d, 0x26C));
    S32(PTR(d, 0x164), 0xC) = 0;
    f32 w = (*(ILPos*)(PTR(d, 0x164) + 0x4)).seg->width;
    if (!(prev.seg->section & 1)) {
        w *= 100.0f;
    }
    F32(d, 0x284) = 0.5f * w;
    F32(d, 0x274) = 0.5f * (w - lbl_8055A488) - 0.305f;
    int calm = S32(d, 0x268) == 0 || S32(d, 0x268) == 3;
    if (!calm) {
        F32(d, 0x274) = F32(d, 0x274) - 0.61f;
    }
    if (F32(d, 0x274) <= 0.0f) {
        fn_802E30C8("%.1f == (%.1f-%.1f)/2-%.1f", F32(d, 0x274), w, lbl_8055A488, 0.305f);
    }
    F32(d, 0x278) = F32(PTR(d, 0x164), 0x40);
    F32(d, 0x280) = F32(PTR(d, 0x164), 0x48);
    F32(d, 0x27C) = F32(PTR(d, 0x164), 0x44);
    U8(d, 0x2FE) = 0;
    f32 speedScale = 0.5f;
    f32 ahead = MAX(lbl_8055A48C, 0.3f * F32(d, 0x270));
    ILPos il;
    fn_80135B9C((LineFollower*)PTR(d, 0x164), ahead, 0, 0, (f32*)(d + 0x50), &il);
    F32(d, 0x54) = speedScale;
    *(ILPos*)(d + 0x68) = il;
    if (((ILPos*)(d + 0x68))->seg->type == 3) {
        F32(d, 0x50) = 40.0f;
    }
    if (il.seg) {
        V2 pos;
        V2 dir;
        il.Pos(&pos);
        il.Dir(&dir);
        f32 inv = 1.0f / (f32)sqrt(MagSq(dir));
        dir.x *= inv;
        dir.y *= inv;
        F32(d, 0x48) = pos.x;
        F32(d, 0x4C) = pos.y;
        F32(d, 0x58) = dir.y;
        F32(d, 0x5C) = -dir.x;
        F32(d, 0x60) = dir.x;
        F32(d, 0x64) = dir.y;
    }
}

void fn_801961F8(u8* d, const char* why) {}

void fn_801961FC(u8* d) {
    F32(d, 0x28) = F32(d, 0x28) * fn_801671FC(CARID(d));
    if (fn_801B89F8()) {
        S32(d, 0x2D0) |= 0x1150;
    }
}


void fn_80196250(f32* outA, f32* outB, s32* sign, f32 a, f32 b, f32 c) {
    f32 x = (1.3333334f + (a - b)) / c;
    if ((f32)AbsD(a) < 0.1f) {
        *outB = 1.0f;
        *outA = 0.0f;
        *sign = 0;
        return;
    }
    if (AbsF(b) < 0.44444445f || SignBit(x) == SignBit(b)) {
        *outA = AbsF(x) / 4.905f;
        *outB = 0.0f;
    } else {
        *outA = 0.0f;
        *outB = AbsF(x) / 11.772001f;
    }
    *sign = a > 0.0f ? 1 : -1;
}

void fn_80196328(u8* d) {
    fn_8018ADBC(CAR(d), 1.0f);
    fn_8018ADB4(CAR(d), 0.0f);
    fn_8018ADAC(CAR(d), 0.0f);
    fn_8018AE24(CAR(d), 0);
    lbl_8055E0D0->SortCar(CARID(d));
    lbl_8055E0D0->SetActive(CARID(d), 0);
}

void fn_8019639C(u8* d) { fn_80194844(d); }

void fn_801963A0(u8* d) {
    fn_801961F8(d, 0);
    f32 v = F32(CAR(d), 0x25D4);
    lbl_8055E57C += 0.033366702f * v;
    lbl_8055E0D0->SetActive(CARID(d), 1);
    fn_801958C4(d);
    fn_801959AC(d);
    fn_80195CA8(d);
}

void fn_80196DC4(u8* d);

void fn_80196414(u8* d) { fn_80196DC4(d); }

void fn_80196418(u8* d) {
    switch (S32(d, 0x210)) {
    case 0:
        fn_80195830(d);
        break;
    case 1:
        break;
    }
}

int fn_8019643C(int i) { return U32(lbl_804348E8[i], 0x10) == 'PCAR'; }

int fn_80196468(int i) {
    s32 n = fn_801B2F24();
    for (; i <= n; i++) {
        if (fn_8019643C(fn_801B2F40(i - 1))) {
            return 1;
        }
    }
    return 0;
}

void fn_801964D0(u8* d) {
    u8* p = PTR(d, 0x28C);
    if (fn_80196468(S32(VI(p)->v10(), 4))) {
        U8(d, 0x2A7) = 1;
        if (fn_80129D18(3, 10) < 5) {
            fn_8018A174(CAR(d));
            f32 s = fn_80129D18(3, 2) ? -1.0f : 1.0f;
            u8* car = CAR(d);
            f32 v = F32(car, 0xD4);
            f32 k = 59.94f * (1000.0f * v) * s;
            RVec3 t;
            t.x = F32(car, 0x3C) * k;
            t.y = F32(car, 0x40) * k;
            t.z = F32(car, 0x44) * k;
            ((RigidBody*)CAR(d))->AddTorque(&t);
        }
    }
}

void fn_801EA18C(RVec3* pos, const RVec3* dir, int a);
void fn_8018AE2C(u8* car, f32 pitch);
void fn_8018AE34(u8* car, f32 roll);


// Steers the truck's attitude: in the air level it against up; on the ground pitch from height and speed.
void fn_801965AC(u8* d) {
    if (S32(CAR(d), 0x2620) != 0) {
        return;
    }
    RVec3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    PVec3 pos = *(PVec3*)(CAR(d) + 0x60);
    fn_801EA18C((RVec3*)&pos, &up, 0);
    f32 h = MaxF(0.0f, F32(CAR(d), 0x64) - pos.v[1]);
    f32 vy = MinF(F32(CAR(d), 0x11C), -0.01f);
    bool air = -h / vy < 1.0f;
    f32 gain = 5.0f;
    if (air) {
        f32 a = gain * PSVECDotProduct(&up, CAR(d) + 0x54);
        a = MinF(1.0f, a);
        fn_8018AE2C(CAR(d), MaxF(a, -1.0f));
        a = gain * PSVECDotProduct(&up, CAR(d) + 0x3C);
        a = MinF(1.0f, a);
        fn_8018AE34(CAR(d), MaxF(a, -1.0f));
    } else {
        f32 range = 1.0f;
        f32 k = MinF(1.0f, AiRamp((f32)__fabs(F32(d, 0x23C)), 0.0f, range));
        k = MaxF(k, 0.0f);
        f32 a = gain * (F32(CAR(d), 0x58) - Lerp(0.7f, -0.4f, k));
        a = MinF(1.0f, a);
        fn_8018AE2C(CAR(d), MaxF(a, -1.0f));
        fn_8018AE34(CAR(d), 0.0f);
    }
}

void fn_80198530(u8* d);
void fn_80196AA0(u8* d);

void fn_801967A4(u8* d) {
    switch (S32(d, 0x210)) {
    case 0:
        fn_80198530(d);
        fn_801965AC(d);
        break;
    case 1:
        fn_80196AA0(d);
        break;
    }
}

void fn_801967FC(u8* d) {
    S32(d, 0x300) = 0;
    if (U8(d, 0x250)) {
        F32(d, 0x254) *= 0.96040004f;
        return;
    }
    f32 v = 0.01f + F32(d, 0x254);
    F32(d, 0x254) = 1.0f < v ? 1.0f : v;
}

}  // extern "C"

// AI drivers gathered for one update pass.
struct CarList {
    s32 count;   // offset 0x0
    u8* cars[8]; // offset 0x4
    void Add(u8* d) { cars[count++] = d; }
};

extern "C" {
int fn_801796B4(void);
int EvaluateBuildQueryCase(int car);

// Updates every active AI driver: paused/scripted ones only get the base update and path step, the rest
// run the full pipeline; then each listed driver's v48.
void fn_8019684C(void) {
    CarList full;
    CarList hold;
    int paused;
    int k;
    int i;
    u8* d;
    full.count = 0;
    hold.count = 0;
    paused = fn_801796B4();
    for (i = 0; i < 8; i++) {
        d = lbl_804349C0[i];
        if (d && EvaluateBuildQueryCase(i) && U8(d, 0x2A4)) {
            if (paused || U8(d, 0x2A5)) {
                hold.Add(d);
            } else {
                full.Add(d);
            }
        }
    }
    for (k = 0; k < hold.count; k++) {
        fn_8019639C(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_8019639C(full.cars[k]);
    }
    for (k = 0; k < hold.count; k++) {
        fn_80196328(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_801963A0(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_80196414(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_80196418(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_801967A4(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_801967FC(full.cars[k]);
    }
    for (k = 0; k < lbl_804349E0.count; k++) {
        ((VSelf*)lbl_804349E0.items[k])->v48();
    }
}

void fn_80196A9C(u8* d) { fn_8019684C(); }

extern const f32 lbl_80562250[2];  // phase ends: 0.1 s, 1 s
const f32 lbl_80562250[2] = {0.1f, 1.0f};
void fn_8018ADD4(void* car, int v);
void fn_8018ADC4(void* car, f32 v);

// Start-line launch: a first push, then hold the line until the other car is ready.
void fn_80196AA0(u8* d) {
    f32 t = F32(d, 0x26C) - F32(d, 0x218);
    int phase;
    for (phase = 0; phase < 2; phase++) {
        if (t < lbl_80562250[phase]) {
            break;
        }
    }
    u8* o = PTR(d, 0x298);
    if (!U8(o, 0x17C) || !U8(o, 0x108)) {
        phase = -1;
    }
    switch (phase) {
    case 0: {
        u8* car = CAR(d);
        RVec3 f;
        AiScale(&f.x, &F32(car, 0x88), -44500.0f);
        ((AICarLink*)d)->body->AddForceAt(&f, &((RigidBody*)CAR(d))->world.pos);
    }
    case 1: {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 ax;
        f32 ay;
        ay = F32(d, 0x44);
        ax = F32(d, 0x40);
        f32 s = -(v.y * ax + -v.x * ay);
        s = MIN(1.0f, s);
        s = MAX(s, -1.0f);
        fn_8018ADAC(CAR(d), s);
        fn_8018ADD4(CAR(d), -1);
        fn_8018ADBC(CAR(d), 0.0f);
        fn_8018ADC4(CAR(d), 1.0f);
        if ((f32)__fabs(F32(d, 0x270)) < 4.4444447f) {
            fn_8018ADB4(CAR(d), 1.0f);
        }
        if (F32(d, 0x270) < 4.4444447f) {
            fn_8018ADC4(CAR(d), 0.0f);
            u8* car = CAR(d);
            RVec3 g;
            AiScale(&g.x, &F32(car, 0x88), -31149.998f);
            LINK(d)->Body()->AddForceAt(&g, &((RigidBody*)CAR(d))->world.pos);
        }
        break;
    }
    case -1:
        break;
    default:
        S32(d, 0x210) = S32(d, 0x214);
        S32(d, 0x214) = 2;
        break;
    }
}

extern "C" int __fpclassifyf(f32 x);

static inline int IsNan(f32 x) { return __fpclassifyf(x) == 1; }
static inline int IsFinite(f32 x) { return __fpclassifyf(x) > 2; }

void fn_80196C90(u8* d) {
    F32(d, 0x144) *= F32(d, 0x14C);
    int any = 0;
    if (U8(d, 0x9C) || U8(d, 0x74)) {
        any = 1;
    }
    if (any) {
        if (SignBit(F32(d, 0xCC)) == SignBit(F32(d, 0x144))) {
            F32(d, 0x144) *= 0.80999994f;
        }
    }
    if ((f32)AbsD(F32(d, 0x144)) < (f32)AbsD(F32(d, 0x148))) {
        f32 t = F32(d, 0x150);
        int ok = 0;
        if (!IsNan(t) && IsFinite(t)) {
            ok = 1;
        }
        if (!ok) {
            F32(d, 0x150) = F32(d, 0x26C) + fn_80129DC4(3, lbl_8055E548, lbl_8055E54C);
        }
    }
    F32(d, 0x148) = F32(d, 0x144);
}

extern "C" void fn_80137788(Pair* p, int car, V2* out);
void fn_801377EC(Pair* p, int car, V2* out);
int fn_8019799C(u8* d, u8* p);
int fn_8019703C(const u8* d, const u8* p);
int fn_80197FE4(u8* d, const u8* p);

// Another car near this one, seen from `car`.
struct NearCar {
    NearCar(Pair* p, int car) {
        pair = p;
        if (p) {
            fn_80137788(p, car, &rel);
            fn_801377EC(p, car, &vel);
            flag = car == p->a ? p->aFlag : p->bFlag;
            other = car == p->a ? p->b : p->a;
        } else {
            rel.x = 0.0f;
            rel.y = 0.0f;
            vel.x = 0.0f;
            vel.y = 0.0f;
            flag = 0;
            other = 0;
        }
    }
    Pair* pair;  // offset 0x0
    V2 rel;      // offset 0x4
    V2 vel;      // offset 0xC
    u8 flag;     // offset 0x14
    s32 other;   // offset 0x18
};

// How many nearby cars each check may react to per frame.
struct NearBudget {
    s32 avoid;
    s32 block;
    s32 draft;
};

static const NearBudget kNearBudget = {4, 0, 8};

// Resets the avoidance state and runs the nearby cars (closest first) through the avoid / block / draft
// checks, each with its own budget.
void fn_80196DC4(u8* d) {
    fn_80196C90(d);
    f32 half = F32(d, 0x274);
    U8(d, 0x74) = 0;
    U8(d, 0x9C) = 0;
    U8(d, 0xFC) = 0;
    S32(d, 0x100) = 0;
    S32(d, 0x98) = 0;
    F32(d, 0x94) = -1000.0f;
    S32(d, 0xC0) = 0;
    F32(d, 0xBC) = 1000.0f;
    U8(d, 0x9C) = 0;
    U8(d, 0x74) = 0;
    f32 lo = -half;
    F32(d, 0xC4) = lo;
    F32(d, 0xD0) = lo;
    F32(d, 0xC8) = half;
    F32(d, 0xD4) = half;
    U8(d, 0x11C) = 0;
    F32(d, 0x120) = 0.0f;
    lbl_8055E0D0->SortCar(CARID(d));
    NearBudget budget = kNearBudget;
    int me;
    int n = lbl_8055E0D0->count - 1;
    for (int i = 0; i < n; i++) {
        me = CARID(d);
        Pair* p = lbl_8055E0D0->Rec(me)->table[lbl_8055E0D0->count * 2 + i];
        if (!p || !(me == p->a ? p->aFlag : p->bFlag)) {
            break;
        }
        NearCar nc(p, me);
        if (nc.pair->close) {
            if (budget.avoid > 0 && fn_8019703C(d, (u8*)&nc)) {
                budget.avoid--;
            }
        } else {
            if (budget.draft > 0 && fn_80197FE4(d, (u8*)&nc)) {
                budget.draft--;
            }
            if (budget.block > 0 && fn_8019799C(d, (u8*)&nc)) {
                budget.block--;
            }
        }
    }
}

int fn_8019700C(int car) {
    u8* o = lbl_804349C0[car];
    int r = 1;
    if (o && U8(o, 0x2A4)) {
        r = 0;
    }
    return r;
}

struct Hit {
    u32 w0;
    u32 w4;
    u32 w8;
    u32 wC;
    u32 w10;
    u8 b14;
    s32 id;
};

int fn_8019703C(const u8* d, const u8* p) {
    f32 z;
    f32 x;
    f32 ax;
    int any = 0;
    z = F32(p, 0x8);
    x = F32(p, 0x4);
    int fast = F32(d, 0x270) > 2.2222223f;
    ax = (f32)__fabs(x);
    bool near = ax < lbl_8055A488 + 1.1f * lbl_8055A488;
    if (!(S32(d, 0x2D0) & 1) && fast && near) {
        if (x > 0.0f) {
            f32 v = F32(d, 0x278) + x;
            if (v < F32(d, 0xBC)) {
                F32(d, 0xBC) = v;
                *(Hit*)(d + 0xA0) = *(Hit*)p;
                U8(d, 0x9C) = 1;
                any = 1;
            }
        } else {
            f32 v = F32(d, 0x278) + x;
            if (v > F32(d, 0x94)) {
                F32(d, 0x94) = v;
                *(Hit*)(d + 0x78) = *(Hit*)p;
                U8(d, 0x74) = 1;
                any = 1;
            }
        }
    }
    if (any) {
        F32(d, 0xCC) = x;
        F32(d, 0xD8) = z;
        S32(d, 0xDC) = S32(p, 0x18);
    }
    if (x > 0.0f) {
        S32(d, 0xC0)++;
    } else {
        S32(d, 0x98)++;
    }
    return 0;
}

/* Helper name unproven */
static inline V2 LerpV2(f32 k, f32 xv, f32 yv, const V2& b) {
    V2 r;
    r.y = LerpT(k, yv, b.y);
    r.x = LerpT(k, xv, b.x);
    return r;
}

void fn_801971AC(u8* d, V2* io) {
    if (S32(d, 0x260) && S32(d, 0x268) != 1) {
        F32(d, 0x25C) += 0.008341676f;
        f32 k = F32(d, 0x25C);
        f32 off = F32(d, 0x264);
        V2 tgt;
        tgt.x = F32(d, 0x48) + F32(d, 0x58) * off;
        tgt.y = F32(d, 0x4C) + F32(d, 0x5C) * off;
        f32 xv = io->x;
        f32 yv = io->y;
        V2 c = LerpV2(k, xv, yv, tgt);
        io->x = c.x;
        io->y = c.y;
    }
}

f32 fn_801973FC(const V2* n, const V2* a, const V2* b);


void fn_8019724C(u8* d, V2* io) {
    if (F32(d, 0x270) > 4.4444447f) {
        s32 o = fn_801671AC(CARID(d));
        u8* car = CAR(d);
        V2 hit;
        V2 dir;
        dir.x = F32(car, 0x70);
        dir.y = F32(car, 0x78);
        f32 l = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
        l = 0.01f > l ? 0.01f : l;
        f32 inv = 1.0f / l;
        dir.x *= inv;
        dir.y *= inv;
        if (fn_8015FBCC(CAR(d), &hit, 0, o)) {
            f32 t = F32(d, 0x26C);
            f32 lo = t - 0.9f;
            f32 hi = 0.066733405f + F32(d, 0x1F8);
            t = t < hi ? t : hi;
            t = t > lo ? t : lo;
            F32(d, 0x1F8) = t;
            F32(d, 0x20C) = fn_801973FC(&dir, &hit, io);
            io->x = hit.x;
            io->y = hit.y;
            if (F32(d, 0x270) > 40.0f) {
                S32(d, 0x2D0) |= 0x40;
            }
            S32(d, 0x2D0) |= 0x800;
        } else {
            f32 dt = F32(d, 0x26C) - F32(d, 0x1F8);
            if (dt < 0.9f) {
                f32 k = F32(d, 0x20C) * (1.0f - dt / 0.9f);
                io->x = io->x + dir.x * k;
                io->y = io->y + dir.y * k;
            }
        }
    }
}

f32 fn_801973FC(const V2* n, const V2* a, const V2* b) {
    V2 v;
    v.x = a->x - b->x;
    v.y = a->y - b->y;
    f32 nx = n->x;
    return nx * v.x + n->y * v.y;
}

void fn_80198488(u8* d);

// Keeps the car between its neighbours: the left/right side hits (0x74/0x9C) narrow the allowed lateral band
// [0xC4, 0xC8]; when the band closes the two cars negotiate who yields, then the car is pulled toward the band.
#pragma push
#pragma opt_lifetimes off  /* Pragma unproven: helps but not exact (PRAGSCAN_2026-11-15) */
// PROVISIONAL-AICAR-NEIGHBOR-BAND-OWNERS: real interpolation input snapshot.
// Existing V2/V2C layouts retained; original helper/input/scope ownership unproven.
// Inherited opt_lifetimes-off and dead blend-test debt retained, not validated here.
// Retail's frame (96) holds two endpoint copies besides tgt/r/c: a caller V2 above tgt with only x stored (sp40)
// and an inline V2 below r with only y stored (sp12). Both are written here; how the original produced them is
// unproven (helper boundary and names PROVISIONAL).
static inline V2 BlendAvoidanceSnapshot(f32 k, f32 xv, f32 yv, const V2& b, f32 bx) {
    V2 ey;
    ey.y = b.y;
    V2 r;
    r.y = LerpT(k, yv, ey.y);
    r.x = LerpT(k, xv, bx);
    return r;
}
// PROVISIONAL-AICAR-NEIGHBOR-BAND-OWNERS: actual push-band update inputs.
// Original private helper/API ownership unproven; no compiler option is added.
static inline void NarrowPushBand(u8* d, f32 push) {
        if (push > 0.0f) {
            f32 lo = F32(d, 0x278) + push;
            F32(d, 0xC4) = F32(d, 0xC4) > lo ? F32(d, 0xC4) : lo;
        } else if (push < 0.0f) {
            f32 hi = F32(d, 0x278) + push;
            F32(d, 0xC8) = F32(d, 0xC8) < hi ? F32(d, 0xC8) : hi;
        }
}
void fn_8019743C(u8* d, u8* out) {
    f32 diff = 0.0f;
    int decay = 1;
    int any = 0;
    if (U8(d, 0x9C) || U8(d, 0x74)) {
        any = 1;
    }
    if (any) {
        fn_80198488(d);
        if (U8(d, 0x74)) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = F32(d, 0x7C);
            f32 relativeCenter = (c0 + Mul(0.5f, F32(d, 0x84)));
            f32 priorLimit = F32(d, 0xC4);
            f32 lo = (0.61f + lbl_8055A488) + (F32(d, 0x278) + relativeCenter);
            F32(d, 0xC4) = priorLimit > lo ? priorLimit : lo;
        }
        if (U8(d, 0x9C)) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = F32(d, 0xA4);
            f32 relativeCenter = (c0 + Mul(0.5f, F32(d, 0xAC)));
            f32 priorLimit = F32(d, 0xC8);
            f32 hi = (F32(d, 0x278) + relativeCenter) - (0.61f + lbl_8055A488);
            F32(d, 0xC8) = priorLimit < hi ? priorLimit : hi;
        }
        NarrowPushBand(d, F32(d, 0xE8));
        u8* side;
        u32 blocked = 0;
        side = 0;
        f32 k = 2.0f;
        if (F32(d, 0xC8) < F32(d, 0xC4)) {
            int lcar;
            int which;
            u8 leftHit = U8(d, 0x74);  // read once: retail tests the loaded byte in both arms
            if (leftHit && U8(d, 0x9C)) {
                int rcar = S32(d, 0xB8);
                lcar = S32(d, 0x90);
                which = ((fn_80193110(d, lcar) & 0xFF) << 1) | (fn_80193110(d, rcar) & 0xFF);
                if (!(which == 0 || which == 3)) {
                    which = (which >> 1) & 1;
                    side = which ? d + 0xA0 : d + 0x78;
                    int car = S32(side, 0x18);
                    blocked = fn_8019309C(d, car, fn_801930DC(d, car)) == 0;
                } else {
                    int v;
                    if ((which & 2) && (v = fn_801930DC(d, S32(d, 0x90))) != 0) {
                        which = 1;
                        v = 1;
                    } else if ((which & 1) && (v = fn_801930DC(d, S32(d, 0xB8))) != 0) {
                        which = 0;
                        v = 1;
                    } else {
                        which = 1;
                        v = 0;
                    }
                    side = which ? d + 0xA0 : d + 0x78;
                    blocked = fn_8019309C(d, S32(side, 0x18), v) == 0;
                }
            } else {
                which = leftHit == 0;
                side = leftHit ? d + 0x78 : d + 0xA0;
                blocked = fn_8019309C(d, S32(side, 0x18), 1) == 0;
            }
            if (which != 0) {
                F32(d, 0xC8) = F32(d, 0xC4);
            } else {
                F32(d, 0xC4) = F32(d, 0xC8);
            }
        } else {
            if (U8(d, 0x74) && (u8)fn_80193110(d, S32(d, 0x90))) {
                k *= 2.0f;
            }
            if (U8(d, 0x9C) && (u8)fn_80193110(d, S32(d, 0xB8))) {
                k *= 2.0f;
            }
        }
        if (blocked) {
            f32 room = F32(side, 0x8);
            if (U8(d, 0x2FD) || room < 0.61f) {
                S32(d, 0x2D0) |= 0x40;
            }
        }
        f32 pos = F32(d, 0x278) + 0.5f * F32(d, 0x27C);
        if (pos < F32(d, 0xC4)) {
            diff = F32(d, 0xC4) - pos;
        } else if (pos > F32(d, 0xC8)) {
            diff = F32(d, 0xC8) - pos;
        }
        if ((f32)__fabs(diff) > 0.01f) {
            if (fn_8019700C(S32(d, 0xDC))) {
                S32(d, 0x2D0) |= 0x40;
                F32(out, 0x8) -= 2.2222223f;
            }
            F32(d, 0xE4) = F32(d, 0x278) + diff;
            F32(d, 0xE8) = 0.0f;
            f32 t = FAbs(diff) / 0.61f;
            t = Clamp01(t);
            f32 cur = F32(d, 0xE0);
            if (cur < t) {
                f32 m = 1.0f - 0.01f * k;
                F32(d, 0xE0) = t + m * m * (cur - t);
            } else {
                F32(d, 0xE0) = t + 0.997f * 0.997f * (cur - t);
            }
            decay = 0;
        } else {
            F32(d, 0xE8) = 0.0f;
        }
    } else {
        F32(d, 0xE8) = 0.0f;
    }
    if (F32(d, 0xE0) > 0.05f) {
        // The target still tests the line-switch blend (now - switch time < length) here and drops the result,
        // like the dead spin clamp in cardmg DetachWheelFromCar; the original's use of it is unknown.
        // PROVISIONAL: the blend picks the line record the target point is read from (both arms the same here).
        // The empty arm is a register copy that only disappears after scheduling, and the avoidance offset (0xE4)
        // is read after the join: retail's order (an `at` read before the test, as before, scheduled it early).
        int blend = F32(d, 0x26C) - F32(d, 0x1D0) < 1.5f;
        u8* line = d;
        if (blend) {
            line = d;
        }
        f32 at = F32(d, 0xE4);
        U8(d, 0x250) = 1;
        V2 ex;
        V2C tgt;
        tgt.x = F32(line, 0x48) + F32(line, 0x58) * at;
        tgt.y = F32(line, 0x4C) + F32(line, 0x5C) * at;
        ex.x = tgt.x;
        f32 xv = ((V2*)out)->x;
        f32 yv = ((V2*)out)->y;
        V2 c = BlendAvoidanceSnapshot(F32(d, 0xE0), xv, yv, tgt, ex.x);
        ((V2*)out)->x = c.x;
        ((V2*)out)->y = c.y;
    }
    if (decay) {
        F32(d, 0xE0) *= 0.99f * 0.99f;
    }
}
#pragma pop

void fn_80197AB8(u8* d, s32 id, f32 a, f32 b, f32 c);

int fn_8019799C(u8* d, u8* p) {
    int id;
    int r = 0;
    int same;
    int ok;
    double ax;
    f32 v;
    f32 dist;
    f32 lim;
    f32 w;
    if (S32(d, 0x2D0) & 2) {
        return 0;
    }
    ok = 1;
    v = -F32(p, 0x10);
    id = S32(p, 0x18);
    if (!(v > 4.4444447f)) {
        same = 0;
        if (id == S32(d, 0x114) && v > 2.2222223f) {
            same = 1;
        }
        if (!same) {
            ok = 0;
        }
    }
    if (ok && id != S32(d, 0x2C4)) {
        v = fn_80137850(p);
        ax = __fabs(v);
        lim = F32(d, 0x278) + F32(p, 0x4);
        dist = (f32)ax;
        w = 5.0f + F32(d, 0x274);
        dist = dist < lim ? dist : lim;
        if (dist < w) {
            fn_80197AB8(d, id, F32(PTR(p, 0x0), 0x4), v, F32(p, 0x10));
            r = 1;
        }
    }
    return r;
}

void fn_80197AB8(u8* d, s32 id, f32 a, f32 b, f32 c) {
    S32(d, 0x100)++;
    int ok = 1;
    if (U8(d, 0xFC)) {
        ok = F32(d, 0xEC) > a;
    }
    if (ok) {
        F32(d, 0xEC) = a;
        u8* rb = fn_8017960C(id);
        V2 v;
        v.x = F32(rb, 0x88);
        v.y = F32(rb, 0x90);
        u8* o = VI(fn_801B2ED0(id))->v18();
        if (o) {
            U8(d, 0xFC) = 1;
            f32 ox;
            f32 vy;
            f32 oy;
            f32 vx;
            vy = v.y;
            oy = F32(o, 0x3C);
            ox = F32(o, 0x38);
            vx = v.x;
            f32 s = 1.1f * (ox * vx + oy * vy);
            F32(d, 0xF8) = b;
            S32(d, 0x114) = id;
            F32(d, 0x108) = F32(d, 0x278) + F32(d, 0x27C) * a;
            F32(d, 0x110) = c;
            F32(d, 0x104) = s;
        }
    }
}

static inline int SignDiffers(f32 a, f32 b) { return SignBit(a) != SignBit(b); }

static inline void FollowingLineValue(u8* d, f32 gap, f32 dir, f32 cur, f32& result) {
    f32 to = F32(d, 0xF8) - gap * dir;
    f32 from = F32(d, 0x278);
    f32 t = Clamp01(Unlerp(cur, 0.0f, F32(d, 0xEC)));
    result = from + t * (to - from);
}

// Following: while the driver tails another car (0xFC), pick the side to pass on, ease the lateral line toward a
// point beside it and match its speed; then pull the target point toward the follow line by the follow weight,
// which fades out once the car is no longer close.
// PROVISIONAL: actual scaled follow-width margin, original helper existence unproven.
static inline f32 FollowingLateralMargin(f32 w) { return 0.6f * (lbl_8055A488 + w); }

void fn_80197BD0(u8* d, u8* out) {
    int fade = 1;
    f32 lo = lbl_8055A488;
    f32 hi = 1.1f * lbl_8055A48C;
    u8* followingDestination;
    if (U8(d, 0xFC)) {
        if (F32(d, 0xEC) < 4.0f || S32(d, 0x100) > 1) {
            fn_8019315C(d, S32(d, 0x114));
            f32 side;
            f32 k = FAbs(F32(d, 0x104));
            f32 w = lo + k * (hi - lo);
            int mine = 0;
            u8* o = lbl_804349C0[S32(d, 0x114)];
            if (o && S32(d, 0x290) == S32(o, 0x114)) {
                mine = 1;
            }
            f32 off;
            side = F32(d, 0xF8);
            off = side - F32(d, 0x108);
            f64 sideMagnitude = __fabs(side);
            int wide = (f32)sideMagnitude > F32(d, 0x274) - FollowingLateralMargin(w);
            if (wide && SignDiffers(off, side) && !mine) {
                off = side > 0.0f ? 1.0f : -1.0f;
            }
            int moved = 0;
            if (S32(d, 0x114) != S32(d, 0x118) || F32(d, 0xEC) > 1.1f) {
                moved = 1;
            }
            if (moved) {
                F32(d, 0x10C) = off;
            }
            f32 gap = 0.915f + 0.5f * (w + lbl_8055A488);
            if (FAbs(off) < gap) {
                int busy = 0;
                if (U8(d, 0x9C) || U8(d, 0x74)) {
                    busy = 1;
                }
                if (busy && SignDiffers(off, F32(d, 0xCC))) {
                    fn_8019309C(d, S32(d, 0xDC), 0);
                }
                f32 currentOffset = F32(d, 0x54);
                f32 dir = F32(d, 0x10C) > 0.0f ? 1.0f : -1.0f;
                f32 followingLine;
                FollowingLineValue(d, gap, dir, currentOffset, followingLine);
                F32(d, 0xF4) = followingLine;
                f32 u = Clamp01(AiRamp(F32(d, 0xEC), 4.0f, -3.3f));
                F32(d, 0xF0) = Lerp(F32(d, 0xF0), Lerp(0.0f, 1.0f, u), 0.5f);
                if (!fn_80193184(d, S32(d, 0x114))) {
                    f32 base = F32(d, 0x270) + F32(d, 0x110);
                    F32(out, 0x8) = Lerp(F32(out, 0x8), Lerp(base, F32(out, 0x8), 0.9f / (f32)S32(d, 0x100)),
                                          F32(d, 0xF0));
                }
                fade = 0;
            }
            followingDestination = out;
            goto followingReady;
        }
        followingDestination = out;
    } else {
        S32(d, 0x114) = -1;
        S32(d, 0x118) = -1;
        followingDestination = out;
    }
followingReady:
    out = followingDestination;
    if (F32(d, 0xF0) > 0.05f) {
        f32 at = F32(d, 0xF4);
        U8(d, 0x250) = 1;
        V2 tgt;
        tgt.x = F32(d, 0x48) + F32(d, 0x58) * at;
        tgt.y = F32(d, 0x4C) + F32(d, 0x5C) * at;
        f32 xv = ((V2*)out)->x;
        f32 yv = ((V2*)out)->y;
        V2 c = LerpV2(F32(d, 0xF0), xv, yv, tgt);
        ((V2*)out)->x = c.x;
        ((V2*)out)->y = c.y;
    }
    if (fade) {
        F32(d, 0xF0) *= 0.972196f;
    }
}

void fn_8019813C(u8* d, const u8* p, f32 a, f32 b);

/* Helper name unproven: clears the flag when the slot's object has byte 0x2A5 set; the boundary is needed (in place: fn_80197FE4 99.01 -> 98.66) */
static inline int UnlessFlagged(const u8* p, int c5) {
    u8* o = lbl_804349C0[S32(p, 0x18)];
    if (o && U8(o, 0x2A5)) {
        c5 = 0;
    }
    return c5;
}

static inline int AdmissionWindow(f32 x, f32 limit, int forward) {
    int result = 0;
    int within = 0;
    if (x < limit && x > -5.0f * lbl_8055A48C) {
        within = 1;
    }
    if (within && forward) {
        result = 1;
    }
    return result;
}

static inline f32 PredictedComponent(f32 position, f32 velocity, f32 time) { return position + time * velocity; }

int fn_80197FE4(u8* d, const u8* p) {
    int r = 0;
    if (!(S32(d, 0x2D0) & 4)) {
        int b = 1;
        s32 st = S32(d, 0x268);
        f32 hi = 1.2f * lbl_8055A488;
        f32 lim = lbl_8055A48C + 5.0f * lbl_8055A48C;
        if (st != 0 && st != 3) {
            b = 0;
        }
        f32 k = b ? 0.5f : 1.0f;
        f32 lateralVelocity = F32(p, 0xC);
        f32 z = PredictedComponent(F32(p, 0x4), lateralVelocity, k);
        F32(d, 0x134) = k;
        f32 x = PredictedComponent(F32(p, 0x8), F32(p, 0x10), k);
        int c1 = F32(p, 0x8) > 0.5f * lbl_8055A48C;
        int c2 = AdmissionWindow(x, lim, c1);
        bool c4 = (f32)__fabs(z) < hi;
        int c5 = 1;
        c5 = UnlessFlagged(p, c5);
        if (c5 && c2 && c4) {
            fn_8019813C(d, p, F32(p, 0x8), x);
            r = 1;
        }
    }
    return r;
}

void fn_8019813C(u8* d, const u8* p, f32 a, f32 b) {
    int ok = 1;
    if (U8(d, 0x11C) && a > F32(d, 0x124)) {
        ok = 0;
    }
    if (ok) {
        U8(d, 0x11C) = 1;
        F32(d, 0x128) = b;
        F32(d, 0x124) = a;
        F32(d, 0x12C) = F32(p, 0x4);
        f32 h = F32(p, 0x10);
        F32(d, 0x130) = (F32(d, 0x270) + h) - 0.8888889f;
        S32(d, 0x138) = S32(p, 0x18);
    }
}


// Lane blending while passing: eases the target lines towards the pass line (by how far into the pass zone the
// car is) and, when the pass slows down, nudges the lateral offset away from the other car.
/* Helper name unproven: the tail of fn_801981A0; the boundary is needed (in place: fn_801981A0 99.14 -> 98.84 with b as a local, 97.71 with F32(d, 0x134) written out) */
// PROVISIONAL: original passing input query names/existence unproven.
static inline f32 PassingEaseLow(void) { return lbl_8055A48C; }
static inline f32 PassingBaseSpeed(const u8* d) { return F32(d, 0x130); }

static inline void EaseAndNudge(u8* t, f32 b, u8* d, f32 lo, f32 hi, f32 x) {
    f32 y = F32(t, 0xC);
    f32 k = Clamp01((F32(d, 0x128) - lo) / (hi - lo));
    F32(t, 0xC) = b + (y - b) * k;
    if (U8(d, 0x9C)) {
        S32(d, 0x140) = 30;
    }
    if (S32(d, 0x140) == 0 && S32(d, 0x268) != 3) {
        f32 hi = 10.0f;
        f32 span = hi - 1.0f;
        f32 lim = 4.0f * lbl_8055A488 * lbl_8055E564;
        f32 r = span * ((x - F32(d, 0x130)) - 13.333333f) / 26.666666f;
        r = span < r ? span : r;
        r = r > 0.0f ? r : 0.0f;
        r = 1.0f + r;
        int go = 0;
        if (F32(d, 0x150) < 0.0f || F32(d, 0x26C) > F32(d, 0x150)) {
            go = 1;
        }
        if (go) {
            F32(d, 0x150) = -1.0f;
            f32 side = S32(d, 0x18) == 1 ? -1.0f : 1.0f;
            f32 sgn = F32(d, 0x12C) - 0.305f * (2.0f * side) > 0.0f ? 1.0f : -1.0f;
            // PROVISIONAL-AICAR-NUDGE-NEGATIVE-LOCAL: actual negative sign value.
            // Original unary-result scope unproven; inherited helper/type/layout debt retained.
            f32 negativeSign = -sgn;
            f32 p = F32(d, 0x144) + 0.08f * r * negativeSign;
            p = lim < p ? lim : p;
            p = p > -lim ? p : -lim;
            F32(d, 0x144) = p;
        }
    }
}

void fn_801981A0(u8* d, u8* t) {
    f32 a;
    if (S32(d, 0x140) > 0) {
        S32(d, 0x140)--;
    }
    if (U8(d, 0x11C)) {
        if (S32(d, 0x138) != S32(d, 0x13C)) {
            F32(d, 0x14C) = fn_80129DC4(3, lbl_8055E55C, lbl_8055E560);
            S32(d, 0x13C) = S32(d, 0x138);
        }
        f32 lo = PassingEaseLow();
        f32 hi = lo + 0.8f * F32(d, 0x2EC) * lo;
        int ok = 1;
        if (U8(d, 0xFC) && S32(d, 0x114) == S32(d, 0x138)) {
            ok = 0;
        }
        if (S32(d, 0x138) != S32(d, 0x2C4) && ok) {
            // PROVISIONAL: name/scope of the existing double fabs result unproven.
            // The original f32 narrowing stays at the comparison.
            f64 absoluteDeviation = __fabs(F32(d, 0x12C));
            if ((f32)absoluteDeviation < lbl_8055E570 * lbl_8055A488) {
                f32 x = F32(t, 0x8);
                a = PassingBaseSpeed(d);
                f32 k = Clamp01((F32(d, 0x128) - lo) / (hi - lo));
                // PROVISIONAL: shared result name/scope unproven; both real stores consume it.
                f32 easedSpeed = a + (x - a) * k;
                F32(d, 0x120) = F32(t, 0x8) = easedSpeed;
                EaseAndNudge(t, F32(d, 0x134), d, lo, hi, x);
            }
        }
    }
    U8(d, 0x154) = 0;
}

// One side's best overtaking gap (0x74 left, 0x9C right; filled by fn_8019703C): the car to pass.
struct SideHit {
    u8 valid;
    Hit hit;
    f32 best;
    int Car() const { return valid ? hit.id : -1; }
};

void fn_80198488(u8* d) {
    SideHit* l = (SideHit*)(d + 0x74);
    SideHit* r = (SideHit*)(d + 0x9C);
    if (l->valid + r->valid + 1 > (int)F32(d, 0x2F4)) {
        int z = S32(d, 0x18) == 0;
        if (z && l->valid) {
            fn_80193138(d, l->Car());
        } else if (!z && r->valid) {
            fn_80193138(d, r->Car());
        }
    }
}

void fn_8018AE08(void* car);
void fn_8018ADCC(void* car, f32 v);
int fn_80167594(int i);
int fn_801675E4(int i);
int fn_80167634(int i);
int fn_80167728(int i);
int fn_80167758(void);
int fn_80167768(f32 throttle);
f32 fn_801DCF48(RVec3* n, f32 x, f32 z);
void PSVECCrossProduct(const void* a, const void* b, void* out);

static inline f32 Ramp(f32 x, f32 lo, f32 range) { return (x - lo) / range; }

static inline f32 ControlsLateral(const V2& v, u8* d) {
    f32 ay = F32(d, 0x44);
    f32 ax = F32(d, 0x40);
    return v.y * ax + -v.x * ay;
}

// The AI driver's per-frame controls: steering toward the line (or the recovery steer when it is far off), the
// throttle/brake/gear from fn_80196250 with speed caps, launch and pit overrides, the reverse-out push, the
// turbo decision and an extra downhill push along the ground when the car is over the turbo speed.
void fn_80198530(u8* d) {
    f32 stopped;
    f32 throttle = 1.0f;
    stopped = 0.0f;
    f32 brake = 0.0f;
    f32 steer;
    int rev = F32(d, 0x28) < stopped;
    int wide = rev ? F32(d, 0x24) < -1.0f : F32(d, 0x24) > 1.0f;
    if (wide) {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 lat = ControlsLateral(v, d);
        if (rev) {
            f32 t = Clamp01(Ramp((f32)__fabs(stopped), 0.0f, 0.05f));
            throttle = Lerp(1.0f, 0.0f, t);
            steer = (lat + 0.9f * F32(CAR(d), 0x128)) / F32(d, 0x24C);
            steer = MIN(1.0f, steer);
            steer = MAX(steer, -1.0f);
        } else {
            steer = lat / F32(d, 0x24C);
        }
    } else {
        steer = F32(d, 0x20);
        steer = MIN(1.0f, steer);
        steer = MAX(steer, -1.0f);
        F32(d, 0x1D4) = F32(d, 0x26C);
        if (F32(d, 0x278) > 0.0f) {
            F32(d, 0x1E0) = -1000.0f;
        }
        S32(d, 0x2D0) |= 0x800;
    }
    fn_801961FC(d);
    if (F32(d, 0x120) != 0.0f) {
        F32(d, 0x28) = MIN(F32(d, 0x28), F32(d, 0x120));
    }
    s32 sign = 1;
    u8* car = CAR(d);
    fn_80196250(&throttle, &brake, &sign, F32(d, 0x28), PSVECDotProduct(car + 0x54, car + 0x118), F32(d, 0x2C));
    f32 grip = 0.0f;
    if (S32(d, 0x268) == 1 && fn_801B3064() < F32(d, 0x26C)) {
        brake = 0.0f;
        u8* c = CAR(d);
        f32 speed = PSVECDotProduct(c + 0x54, c + 0x118);
        f32 hi = 3.5555556f + F32(d, 0x28);
        f32 lo = 1.3333334f + F32(d, 0x28);
        f32 t = Clamp01((speed - lo) / (hi - lo));
        grip = Lerp(0.0f, 1.0f, t);
        f64 absSpeed = __fabs(F32(d, 0x28));
        f32 speedMagnitude = (f32)absSpeed;
        if (speedMagnitude <= __float_epsilon[0]) {
            brake = 1.0f;
        }
    }
    if (U8(d, 0x304)) {
        if (--U8(d, 0x304) > 10) {
            f32 gap = F32(d, 0x2F4) < 2.0f ? 13.333333f : 4.4444447f;
            if (F32(d, 0x28) - F32(d, 0x270) < gap) {
                throttle = 0.0f;
            }
        }
    }
    if (S32(d, 0x2D0) & 0x40) {
        throttle = 0.0f;
    }
    if ((U32(d, 0x2D0) & 0x1150) == 0x1150) {
        steer = 0.0f;
        brake = 1.0f;
    }
    if (S32(d, 0x268) != 3) {
        brake = MaxF(brake, F32(d, 0x2A8));
    }
    switch (S32(d, 0x260)) {
    case 2:
        brake = 0.5f;
        throttle = 0.0f;
        break;
    case 1:
        if (F32(d, 0x270) > 8.888889f) {
            throttle = MIN(throttle, 0.2f);
        }
        break;
    }
    F32(d, 0x2A8) *= 0.9025f;
    f32 full = 1.0f;
    if (brake > 0.01f) {
        throttle = 0.0f;
    }
    if (S32(CAR(d), 0x2620) == 0) {
        steer *= 4.0f;
    }
    fn_801941A8(d, steer);
    fn_80194170(d, throttle);
    fn_801942B8(d, brake);
    if (sign == 1) {
        fn_8018AE08(CAR(d));
    } else {
        fn_8018ADD4(CAR(d), sign);
    }
    fn_8018ADC4(CAR(d), full);
    if (sign == -1) {
        u8* c = CAR(d);
        if (S32(c, 0x2620) >= 3 && F32(c, 0x25D4) < 17.777779f) {
            f32 k = -17800.0f * Clamp01(throttle);
            RVec3 f;
            f.x = F32(c, 0x54) * k;
            f.y = F32(c, 0x58) * k;
            f.z = F32(c, 0x5C) * k;
            ((AICarLink*)d)->body->AddForceAt(&f, &((RigidBody*)c)->mtx.pos);
        }
    }
    if ((U32(d, 0x2D0) & 0x140) == 0x140) {
        fn_801942F0(d, 0);
        fn_8018ADCC(CAR(d), 1.0f);
    } else {
        fn_8018ADCC(CAR(d), grip);
    }
    int pit = 0;
    if (S32(CAR(d), 0x1F0) == 0x50) {
        f32 own = F32(d, 0x26C);
        f32 other = F32((u8*)LINK(d)->Body(), 0x26D8);
        if (own - other < 3.0f) {
            pit = 1;
        }
    }
    if (pit) {
        S32(d, 0x2D0) |= 0x800;
    }
    if (!(S32(d, 0x2D0) & 0x800)) {
        if (fn_80167594(S32(d, 0x290))) {
            F32(CAR(d), 0x25A0) = 0.0f;
        }
        f32 wait = 4.0f;
        int on = ((s32)fn_801769CC()->type >> 19) & 1;
        int late = 0;
        if (F32(d, 0x26C) > F32(d, 0x200) && S32(CAR(d), 0x1F0) != 0x50) {
            late = 1;
        }
        if (on && F32(d, 0x26C) - F32(d, 0x1FC) > wait) {
            int tap = fn_80167758();
            int go = fn_80167768(F32(d, 0x240)) && (!tap || F32(d, 0x26C) - F32(d, 0x204) > 0.016683351f);
            int heat = F32(CAR(d), 0x25A0) >= 0.55f;
            if (go) {
                if (!heat || late) {
                    S32(d, 0x2D0) |= 0x400;
                    F32(d, 0x1FC) = -1000.0f;
                } else if (F32(d, 0x1FC) < 0.0f) {
                    F32(d, 0x1FC) = F32(d, 0x26C);
                }
            }
            int air = F32(CAR(d), 0x2588) > 0.0f;
            if (air) {
                f32 r = fn_80193D20();
                f32 now = F32(d, 0x26C);
                F32(d, 0x1FC) = now;
                F32(d, 0x200) = now + r;
            }
        }
    }
    fn_8018AE24(CAR(d), (S32(d, 0x2D0) >> 10) & 1);
    if (fn_801675E4(S32(d, 0x290))) {
        S32(CAR(d), 0x24) = 0;
    } else {
        S32(CAR(d), 0x24) = S32(CAR(d), 0x28);
    }
    if (fn_80167634(S32(d, 0x290))) {
        F32(CAR(d), 0x5F0) = 0.0f;
    } else {
        F32(CAR(d), 0x5F0) = 1.0f;
    }
    f32 v = F32(d, 0x270);
    if (v > 44.444447f) {
        f32 over = MIN(0.88977873f, F32(d, 0x28) - v);
        over = MAX(over, 0.0f);
        if (over > 0.0f && (f32)__fabs(steer) < 0.05f && fn_80167728(S32(d, 0x290))) {
            u8*& downhillCar = car;
            downhillCar = CAR(d);
            RVec3 n;
            fn_801DCF48(&n, F32(downhillCar, 0x60), F32(downhillCar, 0x68));
            u8* p = PTR(d, 0x1A0);
            RVec3 dir;
            dir.Set(F32(p, 0x8), 0.0f, F32(p, 0xC));
            RVec3 side;
            PSVECCrossProduct(&n, &dir, &side);
            PSVECCrossProduct(&side, &n, &dir);
            f32 m = PSVECMag(&dir);
            m = MAX(0.01f, m);
            f32 inv = 1.0f / m;
            dir.x *= inv;
            dir.y *= inv;
            dir.z *= inv;
            dir.y *= 1.1f;
            f32 k = over * F32(CAR(d), 0xD4) / 0.016683351f;
            dir.x *= k;
            dir.y *= k;
            dir.z *= k;
            ((AICarLink*)d)->body->AddForceAt(&dir, &((RigidBody*)downhillCar)->mtx.pos);
        }
    }
}

static inline void RemoveFromList(u8* d) {
    for (int i = 0; i < lbl_804349E0.count; i++) {
        if (lbl_804349E0.items[i] == d) {
            lbl_804349E0.items[i] = lbl_804349E0.items[--lbl_804349E0.count];
            break;
        }
    }
}

}  // extern "C"

ListedDriver::~ListedDriver(void) { RemoveFromList((u8*)this); }

extern "C" {

void fn_80198E7C(int car) {
    u8* o = lbl_804349C0[car];
    if (U8(o, 0x2A4)) {
        fn_801964D0(o);
    }
}

void fn_80198EA0(int car) { fn_80198E7C(car); }

}  // extern "C"

u32 AIDriver::Flags(void) { return 0; }

