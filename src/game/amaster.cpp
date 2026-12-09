// Arena masters (0x801B81E0-0x801B8B84): the current event's game mode ("master"), created by
// event type, and the global functions that forward to it; a few GameMode helpers; and the null
// master used when the event has none. Names are guesses apart from the messages and keys.
#include "game/common.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/racesetup.h"
#include "game/gamedb.h"

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void InitTutorial(void);
void ShutdownTutorialChallenges(void);
void StartTutorialChallenge(void);
void UpdateTutorial(void);
void DrawTutorial(void);
f32 GetTutorialTime(void);
int HandleTutorialKey(int a, int b);
int GetTutorialTaskState(void);
int IsTutorialDone(int car);
int QueryTutorialTask(int a, int b, int c);
int IsTutorialTaskActive(void);
void fn_8027DED8(int car, struct Damage* d);
int fn_801CB6B4(int a, int b, int c);
void TeleportCarToTrack(int car);
void TeleportCarNearPlace(int a, int b);
void InitializeDeitySnapshot(void* r);
int CreateSubTaskManager(int a);
}

int GetNumPlayers(void);

void* operator new(size_t size, const char* tag);

struct Damage {
    u8 pad0[0x50];
    f32 amount;  // offset 0x50
};

// The master for events without one of their own.
class NullArenaMaster : public GameMode {
public:
    virtual ~NullArenaMaster(void) {}
    virtual int vfE4(void) { return 1; }
    virtual void vf10(void) {}
    virtual void vf0C(void) {}
    virtual int vf20(int car) const { return 1; }
    virtual int vf24(void) const { return 0; }
    virtual void vf4C(int p) const {}
    virtual void vfB8(ZoneResults* r) {}
    virtual void vfC0(void) {}
    virtual void vfC4(void) {}
    virtual int Collide(int a, int b) {
#ifndef __MWERKS__
        // PORT: retail's body is a bare blr, so the (unused) result is r3 = this; give the PC the same value.
        return (int)(size_t)this;
#endif
    }
    virtual f32 vf38(void) { return 4.0f; }
    virtual int vf54(int p) { return (GetNumPlayers() > 1) ? 0x160B : 0x564B; }
    virtual int vf100(void) { return 1; }
    virtual int Started1C(int car) { return 1; }
    virtual int Started20(int car) { return 1; }
    virtual int vfD4(int car) { return 0; }
};

extern "C" {
GameMode* CreateZoneMaster(const RaceSetup* s);
GameMode* CreateRingChalMaster(const RaceSetup* s);
GameMode* CreateBetaMaster(const RaceSetup* s);
GameMode* CreateCrushMaster(const RaceSetup* s);
}

ModuleTag lbl_8055E738;
u32 lbl_8055E740 = ARGB(0xFF, 0xFF, 0, 0);
GameMode* gCurrentArenaMaster;     // current master
u8 gGreenFlagStarted;            // race started
u32 gArenaEventType;           // event type
f32 gTimeSinceArenaDone;           // time since the master finished
f32 damageFactor = 1.0f;    // damage factor
f32 lbl_80436D08[8];

extern "C" {

GameMode* CreateArenaMaster(const RaceSetup* s) {
    switch (s->opts.type) {
    case 0x180201:
        return CreateZoneMaster(s);
    case 0x180303:
        return CreateRingChalMaster(s);
    case 0x180302:
        return CreateBetaMaster(s);
    case 0x180304:
        return CreateCrushMaster(s);
    default:
        GamePanic("Can't create master for arena event 0x%x", s->opts.type);
        return NULL;
    }
}

void InitializeArenaMaster(const RaceSetup* s) {
    u32 type = s->opts.type;
    gArenaEventType = type;
    if (type & 0x200) {
        gCurrentArenaMaster = CreateArenaMaster(s);
    } else {
        gCurrentArenaMaster = new ("null_amaster") NullArenaMaster;
    }
    damageFactor = GetEvent(s->opts.event)->node->GetFloat("damage_factor", 1.0f);
    gGreenFlagStarted = 0;
    InitTutorial();
    gTimeSinceArenaDone = 0.0f;
}

void fn_801B8318(void) { gCurrentArenaMaster->vfF4(); }

void ShutdownArenaMaster(void) {
    ShutdownTutorialChallenges();
    delete gCurrentArenaMaster;
    gCurrentArenaMaster = NULL;
    for (int i = 0; i < 8; i++) {
        lbl_80436D08[i] = 0.0f;
    }
}

GameMode* GetGameMode(void) { return gCurrentArenaMaster; }

void ResetMasterState(void) {
    gCurrentArenaMaster->vf10();
    gGreenFlagStarted = 0;
    for (int i = 0; i < 8; i++) {
        lbl_80436D08[i] = 0.0f;
    }
    StartTutorialChallenge();
    gTimeSinceArenaDone = 0.0f;
}

void GameMode::vf10(void) {}

void UpdateArenaMaster(void) {
    gCurrentArenaMaster->vf0C();
    UpdateTutorial();
    if (gCurrentArenaMaster->vf24()) {
        gTimeSinceArenaDone += 0.016683351f;
    } else {
        gTimeSinceArenaDone = 0.0f;
    }
}

void GameMode::vf0C(void) {}

void fn_801B848C(int p) { gCurrentArenaMaster->vf14(p); }

void fn_801B84A4(int p) { gCurrentArenaMaster->vf4C(p); }

void GameMode::vf4C(int p) const {}

void fn_801B84C0(int p) { gCurrentArenaMaster->vf50(p); }

int fn_801B84D8(int p) { return gCurrentArenaMaster->vf54(p); }

int GameMode::vf54(int p) { return 0; }

void StartGreenFlag(void) {
    gGreenFlagStarted = 1;
    gCurrentArenaMaster->vf18();
}

int HasGreenFlagStarted(void) { return gGreenFlagStarted; }

int fn_801B851C(int car) {
    if (IsTutorialDone(car)) {
        return 0;
    }
    return gCurrentArenaMaster->Started1C(car);
}

int IsCarRacing(int car) { return gCurrentArenaMaster->Started20(car) && !GetTutorialTaskState(); }

int fn_801B85CC(void) { return gCurrentArenaMaster->vf24(); }

void HandleCarContact(int a, int b, int c, int d) { gCurrentArenaMaster->vf90((RaceCarRec*)a, (RaceCarRec*)b, (void*)c, (const f32*)d); }

void NotifyCarsCollided(int a, int b) { gCurrentArenaMaster->Collide(a, b); }

int HandleCarRespawn(int a, int b, int c) {
    if (QueryTutorialTask(a, b, c)) {
        return 1;
    }
    return gCurrentArenaMaster->vfA0((Respawn*)a, b, c);
}

void fn_801B86A4(int car) { gCurrentArenaMaster->vfAC(car); }

void ApplyDamageFactor(int car, Damage* d) {
    gCurrentArenaMaster->vfB4(car, d);
    d->amount *= damageFactor;
    fn_8027DED8(car, d);
}

int fn_801B8728(int p) {
    gCurrentArenaMaster->vfB8((ZoneResults*)p);
    return gCurrentArenaMaster->vfE4() == 0;
}

void fn_801B8778(void) { gCurrentArenaMaster->vfC0(); }

void fn_801B878C(void) { gCurrentArenaMaster->vfC4(); }

int HandleMasterKey(int p, int key) {
    if (HandleTutorialKey(p, key)) {
        return 1;
    }
    return gCurrentArenaMaster->vf8C(p, key);
}

int GameMode::vf8C(int p, int key) { return 0; }

int fn_801B880C(void) { return gCurrentArenaMaster->vf84(); }

void fn_801B8820(void) { gCurrentArenaMaster->vf40(); }

void fn_801B8834(void) { gCurrentArenaMaster->vf44(); }

int fn_801B8848(void) { return gCurrentArenaMaster->vf34(); }

int fn_801B885C(int p) { return gCurrentArenaMaster->vf3C(p); }

int fn_801B8874(void) {
    if (IsTutorialTaskActive()) {
        DrawTutorial();
        return 1;
    }
    return gCurrentArenaMaster->vf88();
}

f32 fn_801B88BC(void) {
    if (IsTutorialTaskActive()) {
        return GetTutorialTime();
    } else {
        return gCurrentArenaMaster->vf38();
    }
}

int fn_801B8900(void) { return gCurrentArenaMaster->vf80(); }

int fn_801B8914(void) { return gCurrentArenaMaster->vf30(); }

int GetMasterRespawn(int a, int b, int c) { return gCurrentArenaMaster->vfB0(a, (Respawn*)b, c); }

f32 fn_801B8950(int i) { return lbl_80436D08[i]; }

void fn_801B8964(int i, f32 v) { lbl_80436D08[i] = v; }

void MasterModuleInit(void) { gCurrentArenaMaster->vf6C(); }

void fn_801B898C(void) { gCurrentArenaMaster->vf70(); }

void fn_801B89A0(void) { gCurrentArenaMaster->vf74(); }

void fn_801B89B4(void) { gCurrentArenaMaster->vf78(); }

int MasterModuleKey(int p) { return gCurrentArenaMaster->vf7C(p); }

int fn_801B89E0(void) { return gTimeSinceArenaDone > 4.0f; }

int fn_801B89F8(void) { return gTimeSinceArenaDone > 4.0f; }

}  // extern "C"

int GameMode::Collide(int a, int b) { return fn_801CB6B4(a, b, 2); }

int GameMode::Started1C(int car) {
    if (gGreenFlagStarted) {
        return vf1C(car);
    }
    return 0;
}

int GameMode::Started20(int car) {
    if (gGreenFlagStarted) {
        return vf20(car);
    }
    return 0;
}

void GameMode::vfAC(int car) { TeleportCarToTrack(car); }

void GameMode::vfA8(int a, int b) { TeleportCarNearPlace(a, b); }

void GameMode::FillResults(void* r) { InitializeDeitySnapshot(r); }

int GameMode::CreateSubTaskMgr(void) { return CreateSubTaskManager(0); }
