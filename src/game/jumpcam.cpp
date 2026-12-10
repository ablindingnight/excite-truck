// JumpCam (0x8026B118-0x8026B844): jump points read from the event's jump file; when the local
// player launches off one, the camera switches to a jump view with heart/whoosh sounds. Names are
// guesses apart from the messages and keys.
// Talks to: cammgr, phystask, ground, sound, options.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/sound.h"
#include "game/v2.h"

#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/racer_camera_slot.h"
#include "game/mathutil.h"
#include "game/cartypes.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
char* strncpy(char* d, const char* s, size_t n);
char* strchr(const char* s, int c);
char* strcat(char* d, const char* s);
void* memset(void* p, int c, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
int ResourceExists(const char* name);
ValueTable* LoadValueTable(const char* name);  // load value file
void FreeValueTable(ValueTable* t);
void GetOrSetOptionFloat(int section, const char* name, f32* v);  // register a tunable
s32 GetPhysViewCount(void);
void SetPauseState(int on);
void SetPrimaryOnlyFlag(void);
void ClearSoundPrimaryOnly(void);
void fn_802C2C68(int a, int b);
void SetPhysicsSpeedMode(int mode);
int GetRacerCount(void);
void SetCameraNextMode(int cam, int player, int unk);
f32 GetGroundHeightKeepHint(const s16* hint, f32 x, f32 z);  // ground height
}

extern "C" GameSound* CreateSound2D(const char* name, int a);


struct JumpCar {
    u8 pad0[0x60];
    f32 x;     // offset 0x60
    f32 y;     // offset 0x64
    f32 z;     // offset 0x68
    s16 hint;  // offset 0x6C
    u8 pad6E[0x1F0 - 0x6E];
    s32 type;  // offset 0x1F0
    u8 pad1F4[0x2620 - 0x1F4];
    s32 airborne;  // offset 0x2620
};

extern "C" JumpCar* GetRaceCarRec(int id);

struct JumpPt {
    JumpPt(void) {}
    f32 x;    // offset 0x0
    f32 z;    // offset 0x4
    f32 rad;  // offset 0x8
};

struct JumpState {
    u8 active;   // offset 0x0
    f32 time;    // offset 0x4
    f32 blend;   // offset 0x8
    s32 jump;    // offset 0xC
};

extern f32 gPhysicsTime;  // race clock

f32 gJumpCamEffectsVolume = 1.0f;  // effects volume

s32 gJumpCamPointCount;       // jump count
GameSound* gJumpCamWhooshSound;   // whoosh
GameSound* gJumpCamHeartSound;   // heartbeat
JumpPt gJumpCamPoints[16];
JumpState gJumpCamStates[8];

CameraRacerSlot::CameraRacerSlot(void) {}

extern "C" {

void LoadSoundWithVolume(GameSound** out, const char* name) {
    *out = CreateSound2D(name, 0);
    if (*out) {
        (*out)->SetVolume(gJumpCamEffectsVolume);
    }
}

void ReleaseGameSound(GameSound** p) {
    if (*p) {
        delete *p;
        *p = 0;
    }
}

void ParseJumpPointData(ValueNode* n) {
    JumpPt* j = &gJumpCamPoints[gJumpCamPointCount];
    ValPoint pt = n->GetPoint("pt");
    j->x = pt.x;
    j->z = pt.y;
    j->rad = n->GetFloat("rad", 1.0f);
}

void LoadJumpCameraData(void) {
    char name[24];
    gJumpCamPointCount = 0;
    const char* file = GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("jump_file", 0);
    if (file) {
        strncpy(name, file, 11);
        char* dot = strchr(name, '.');
        if (dot) {
            *dot = 0;
        }
        strcat(name, ".val");
        if (!ResourceExists(name)) {
            DebugPrint("JumpCam: Could not open jump file %s!", name);
        } else {
            ValueTable* t = LoadValueTable(name);
            int i = 0;
            ValueNode* n;
            do {
                n = t->GetChild(i++);
                if (n && !strcasecmp(n->GetName(), "Jump")) {
                    ParseJumpPointData(n);
                    gJumpCamPointCount++;
                }
            } while (n);
            FreeValueTable(t);
            DebugPrint("JumpCam: Loaded %d jumps from file %s", gJumpCamPointCount, name);
        }
    } else {
        DebugPrint("JumpCam: no jumps file");
    }
}

void HandleJumpCameraActivation(int player) {
    f32 now = gPhysicsTime;
    JumpCar* c = GetRaceCarRec(player);
    if (GetPhysViewCount() == 1 && c->type == kCarPlayer) {
        JumpState* s = &gJumpCamStates[player];
        if (s->active) {
            if ((c->airborne >= 2 && now - s->time > 1.0f) || now - gJumpCamStates[player].time > 3.0f) {
                s->active = 0;
                if (gJumpCamHeartSound) {
                    gJumpCamHeartSound->Stop();
                }
            } else {
                SetPauseState(1);
                SetPrimaryOnlyFlag();
                if (gJumpCamHeartSound) {
                    gJumpCamHeartSound->PlayLoop();
                }
                fn_802C2C68(0, 1);
                SetPhysicsSpeedMode(2);
                gJumpCamStates[player].blend = 0.85f;
            }
        } else {
            V2 p;
            int found;
            int i;
            found = 0;
            p.x = c->x;
            p.y = c->z;
            for (i = 0; i < gJumpCamPointCount && !found; i++) {
                JumpPt* j = &gJumpCamPoints[i];
                V2C d(p.x - j->x, p.y - j->z);
                if (d.x * d.x + d.y * d.y < Sq(j->rad)) {
                    s->jump = i;
                    found = 1;
                    s->time = now;
                }
            }
            if (now - gJumpCamStates[player].time < 1.0f && c->airborne == 0) {
                if (c->y - GetGroundHeightKeepHint(&c->hint, c->x, c->z) > 1.0f) {
                    s->active = 1;
                    if (gJumpCamWhooshSound) {
                        gJumpCamWhooshSound->Play();
                    }
                }
            } else {
                fn_802C2C68(-1, 0);
                ClearSoundPrimaryOnly();
                SetPhysicsSpeedMode(1);
                SetPauseState(0);
                gJumpCamStates[player].blend = 0.0f;
            }
        }
    }
}


}  // extern "C"

// Debug dump; unreferenced, so the linker strips it, but its strings stay in .data.
void JumpCamDump(void) {
    DebugPrint("JumpCam Dump:");
    for (int i = 0; i < gJumpCamPointCount; i++) {
        DebugPrint("%d: (%0.3f,%0.3f), %0.2fm", i, gJumpCamPoints[i].x, gJumpCamPoints[i].z, gJumpCamPoints[i].rad);
    }
}

extern "C" {

void InitializeSoundEffects(void) {
    LoadJumpCameraData();
    GetOrSetOptionFloat(4, "effects_volume", &gJumpCamEffectsVolume);
    LoadSoundWithVolume(&gJumpCamHeartSound, "heart.sfx");
    LoadSoundWithVolume(&gJumpCamWhooshSound, "whoosh.sfx");
}

void FreeJumpCams(void) {
    gJumpCamPointCount = 0;
    ReleaseGameSound(&gJumpCamWhooshSound);
    ReleaseGameSound(&gJumpCamHeartSound);
}

void ClearJumpCamStates(void) { memset(gJumpCamStates, 0, sizeof(gJumpCamStates)); }

void UpdateJumpCams(void) {
    if (gJumpCamPointCount > 0) {
        for (int i = 0; i < GetRacerCount(); i++) {
            HandleJumpCameraActivation(i);
        }
    }
}

int GetJumpCamBlend(int player, f32* out) {
    if (gJumpCamStates[player].active) {
        *out = gJumpCamStates[player].blend;
        return 1;
    }
    return 0;
}

int SelectJumpCam(int player, int cam) {
    if (gJumpCamStates[player].active) {
        SetCameraNextMode(11, cam, 0);
        return 1;
    }
    return 0;
}

int IsPlayerActive(int player) { return gJumpCamStates[player].active; }

}  // extern "C"
