// Unused: the slow-motion TV view after takeoff. No event in Excite Race, Challenge, Versus or Tutorial
// supplies "jump_file", so the point count stays zero. Retry, Restart and replay cannot activate the view.
// Setup still reads the effects volume and requests heartbeat and whoosh sounds. Teardown releases any it got.
// Physics clears the racer states on reset. UpdateJumpCams runs but does nothing, even on paused ticks.
// This feature sends no TV request, adds no camera rumble and never gives the computer control of the truck.
// Talks to: phystask, eve, options, sound, cammgr, playcar.
#include "game/menumus.h"
#include "game/vidsetup.h"
#include "game/deity.h"

// The video setup hook reaches an empty glare routine.
void SetJumpCamGlare(int , int );
#include <string.h>
#include "game/common.h"
#include "game/jumpcam.h"
#include "game/carbody.h"
#include "game/cammgr.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/res.h"
#include "game/ground.h"
#include "game/valtable.h"
#include "game/log.h"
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


struct JumpPt {
    // Leaves the 16 static jump point slots zeroed. No shipped contest selects a jump_file to fill them.
    JumpPt(void) {}
    // World x, z and radius (default 1) of a jump point. Never filled: no shipped event has a "jump_file".
    f32 x;    // offset 0x0
    f32 z;    // offset 0x4
    f32 rad;  // offset 0x8
};

struct JumpState {
    // 1 while the jump camera runs. Stays 0 as shipped: with no jump points UpdateJumpCams does nothing.
    u8 active;   // offset 0x0
    // Unused: physics time the truck was last inside a jump point's radius.
    f32 time;    // offset 0x4
    // Unused: the camera rumble level while active (0.85), given out by GetJumpCamBlend.
    f32 blend;   // offset 0x8
    // Index of the jump point entered; never read.
    s32 jump;    // offset 0xC
};


f32 gJumpCamEffectsVolume = 1.0f;  // effects volume

s32 gJumpCamPointCount;       // jump count
GameSound* gJumpCamWhooshSound;   // whoosh
GameSound* gJumpCamHeartSound;   // heartbeat
JumpPt gJumpCamPoints[16];
JumpState gJumpCamStates[kRaceCarSlots];

// Adds no initialization to the four static crash orbit camera slots.
CameraRacerSlot::CameraRacerSlot(void) {}

// Stores the 2D UI sound returned by CreateSound2D and applies the jump camera effects volume if it exists.
void LoadSoundWithVolume(GameSound** out, const char* name) {
    *out = CreateSound2D(name, kSndClassUi);
    if (*out) {
        (*out)->SetVolume(gJumpCamEffectsVolume);
    }
}

// Deletes a non-null sound and clears the caller's pointer.
void ReleaseGameSound(GameSound** sound) {
    if (*sound) {
        delete *sound;
        *sound = 0;
    }
}

// Unused: stores a Jump child's point as world X and Z, with radius 1 unless rad overrides it.
void ParseJumpPointData(ValueNode* node) {
    JumpPt* j = &gJumpCamPoints[gJumpCamPointCount];
    ValPoint pt = node->GetPoint("pt");
    j->x = pt.x;
    j->z = pt.y;
    j->rad = node->GetFloat("rad", 1.0f);
}

// Clears the count. A jump_file would name a .val table with one Jump child per point.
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
            ValueTable* table = LoadValueTable(name);
            int i = 0;
            ValueNode* node;
            do {
                node = table->GetChild(i++);
                if (node && !strcasecmp(node->GetName(), "Jump")) {
                    ParseJumpPointData(node);
                    gJumpCamPointCount++;
                }
            } while (node);
            FreeValueTable(table);
            DebugPrint("JumpCam: Loaded %d jumps from file %s", gJumpCamPointCount, name);
        }
    } else {
        DebugPrint("JumpCam: no jumps file");
    }
}

// Unused: needs loaded points, one view and a player truck. Each inactive tick inside a radius stamps
// the time. Even the initial zero stamp counts. Less than a second later, no wheels down and height over 1
// activate the view and play the whoosh if available. Later active ticks request slow motion and loop any
// heartbeat until two wheels or more are down after one second, or three seconds pass, measured from the stamp.
void HandleJumpCameraActivation(int player) {
    f32 now = gPhysicsTime;
    CarBody* c = GetRaceCarRec(player);
    if (GetPhysViewCount() == 1 && c->def.type == kCarPlayer) {
        JumpState* s = &gJumpCamStates[player];
        if (s->active) {
            if ((c->groundedWheels >= 2 && now - s->time > 1.0f) || now - gJumpCamStates[player].time > 3.0f) {
                s->active = 0;
                if (gJumpCamHeartSound) {
                    gJumpCamHeartSound->Stop();
                }
            } else {
                SetRaceMusicPaused(1);
                SetPrimaryOnlyFlag();
                if (gJumpCamHeartSound) {
                    gJumpCamHeartSound->PlayLoop();
                }
                SetJumpCamGlare(0, 1);
                SetPhysicsSpeedMode(kPhysicsSlowMotion);
                gJumpCamStates[player].blend = 0.85f;
            }
        } else {
            V2C p;
            int found;
            int i;
            found = 0;
            p.SetXZ(c->mtx.pos);
            for (i = 0; i < gJumpCamPointCount && !found; i++) {
                JumpPt* j = &gJumpCamPoints[i];
                V2C d(p.x - j->x, p.y - j->z);
                if (Len2(d.x, d.y) < Sq(j->rad)) {
                    s->jump = i;
                    found = 1;
                    s->time = now;
                }
            }
            if (now - gJumpCamStates[player].time < 1.0f && c->groundedWheels == 0) {
                if (c->mtx.pos.y - GetGroundHeightKeepHint(c->hint, c->mtx.pos.x, c->mtx.pos.z) > 1.0f) {
                    s->active = 1;
                    if (gJumpCamWhooshSound) {
                        gJumpCamWhooshSound->Play();
                    }
                }
            } else {
                SetJumpCamGlare(-1, 0);
                ClearSoundPrimaryOnly();
                SetPhysicsSpeedMode(kPhysicsRealTime);
                SetRaceMusicPaused(0);
                gJumpCamStates[player].blend = 0.0f;
            }
        }
    }
}

// Unused: the linker drops this point listing.
void JumpCamDump(void) {
    DebugPrint("JumpCam Dump:");
    for (int i = 0; i < gJumpCamPointCount; i++) {
        DebugPrint("%d: (%0.3f,%0.3f), %0.2fm", i, gJumpCamPoints[i].x, gJumpCamPoints[i].z, gJumpCamPoints[i].rad);
    }
}

// Loads jump camera data, syncs effects_volume and requests the heart and whoosh sounds with that volume.
void InitializeSoundEffects(void) {
    LoadJumpCameraData();
    GetOrSetOptionFloat(4, "effects_volume", &gJumpCamEffectsVolume);
    LoadSoundWithVolume(&gJumpCamHeartSound, "heart.sfx");
    LoadSoundWithVolume(&gJumpCamWhooshSound, "whoosh.sfx");
}

// Resets the jump camera point count and releases the whoosh and heartbeat sounds, clearing both pointers.
void FreeJumpCams(void) {
    gJumpCamPointCount = 0;
    ReleaseGameSound(&gJumpCamWhooshSound);
    ReleaseGameSound(&gJumpCamHeartSound);
}

// Zeros every racer's jump camera state on physics reset, including activation, timing and blend.
void ClearJumpCamStates(void) { memset(gJumpCamStates, 0, sizeof(gJumpCamStates)); }

// Runs but does nothing in shipped races. The zero point count skips the entire racer loop.
void UpdateJumpCams(void) {
    if (gJumpCamPointCount > 0) {
        for (int i = 0; i < GetRacerCount(); i++) {
            HandleJumpCameraActivation(i);
        }
    }
}

// Returns zero without writing CameraRumble's output because no jump camera becomes active.
int GetJumpCamBlend(int player, f32* out) {
    if (gJumpCamStates[player].active) {
        *out = gJumpCamStates[player].blend;
        return 1;
    }
    return 0;
}

// Returns zero to UpdateCameraTracking. The TV request needs an active jump camera.
int SelectJumpCam(int player, int cam) {
    if (gJumpCamStates[player].active) {
        SetCameraNextMode(kCamTv, cam, 0);
        return 1;
    }
    return 0;
}

// Returns the activation byte used in driver selection. It stays zero without jump points in shipped events.
int IsJumpCamActive(int player) { return gJumpCamStates[player].active; }
