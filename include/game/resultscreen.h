#ifndef GAME_RESULTSCREEN_H
#define GAME_RESULTSCREEN_H

#include <string.h>
#include "game/artplayer.h"
#include "game/stopsound.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/locale.h"
#include "game/strcopy.h"

extern f32 gPhysicsTime;

namespace {

// State shared by the challenge results screens (ringchal RingResults, crushmaster CrushResults, zone ZoneHud). Names are unconfirmed.
struct ResultsScreen {
    s32 state;               // offset 0x0
    f32 start;               // offset 0x4
    u8 b8;                   // offset 0x8
    u8 b9;                   // offset 0x9
    u8 padA[2];
    ArtAnimManager* layout;  // offset 0xC
    u8 noBonus;              // offset 0x10
    u8 pad11[3];

    // Accessor name unproven. The key handler reads the state through it once and directly afterwards,
    // which is why retail loads the field twice (this used to be forced with a volatile field).
    int Active(void) const { return state != 0; }
};

// Sound cues, score text and animation controls shared by the ring and crush challenges.
struct ChallengeResults : ResultsScreen {
    GameSound* sBonus;    // offset 0x14
    GameSound* sNoBonus;  // offset 0x18
    GameSound* s1C;       // offset 0x1C
    u8 b20;            // offset 0x20
    u8 pad21[3];
    GameSound* s24;       // offset 0x24
    GameSound* s28;       // offset 0x28
    GameSound* s2C;       // offset 0x2C
    char countText[0x14];   // offset 0x30
    char timeLeft[0x14];    // offset 0x44
    char bonusTitle[0x14];  // offset 0x58
    char finalScore[0x14];  // offset 0x6C
    char grade[0xA];        // offset 0x80
    char noBonusScore[0x14];  // offset 0x8A
    char timeBonus[0x14];   // offset 0x9E
    char bB2[0x14];         // offset 0xB2
    char bC6[0x14];         // offset 0xC6
    char complete[0x14];    // offset 0xDA
    u8 padEE[2];
    s32 fF0;   // offset 0xF0
    s32 fF4;   // offset 0xF4
    s32 fF8;   // offset 0xF8
    s32 fFC;   // offset 0xFC
    s32 f100;  // offset 0x100
    s32 f104;  // offset 0x104

    void Unload(void) {
        if (layout) {
            delete layout;
            layout = 0;
        }
        if (sBonus) {
            delete sBonus;
            sBonus = 0;
        }
        if (sNoBonus) {
            delete sNoBonus;
            sNoBonus = 0;
        }
        if (s1C) {
            delete s1C;
            s1C = 0;
        }
        if (s24) {
            delete s24;
            s24 = 0;
        }
        if (s28) {
            delete s28;
            s28 = 0;
        }
        if (s2C) {
            delete s2C;
            s2C = 0;
        }
    }

    static void Play(GameSound* s) {
        if (s) {
            s->Play();
        }
    }

    void SkipTimeBonus(void) {
        f32 now = gPhysicsTime;
        if (state == 1 && !noBonus && start > 0.0f && now - start < 1.0f) {
            noBonus = 1;
            if (layout) {
                layout->SkipToEnd();
            }
            StopSound(sBonus);
            StopSound(sNoBonus);
            StopSound(s28);
            StopSound(s2C);
            start = gPhysicsTime - 1.0f;
            b8 = 0;
        }
    }

    void UpdateScore(int score, int bonus) {
        FormatIntegerBuffer(finalScore, 0x14, score);
        FormatIntegerBuffer(noBonusScore, 0x14, score - bonus);
        {
            int g = FindGradeForScore(score);
            if (g != -1) {
                SafeStrCopy(grade, GetGradeDisplayName(g), 0xA);
            } else {
                SafeStrCopy(grade, "-", 0xA);
            }
        }
        if (fF8) {
            b8 = 0;
        }
        switch (state) {
        case 0:
            layout->Start(fF4);
            if (strlen(complete)) {
                PlayIdle(s2C);
            } else {
                PlayIdle(s28);
            }
            if (bonus > 0) {
                Play(sBonus);
            } else {
                Play(sNoBonus);
            }
            state = 1;
            break;
        case 1:
            if (fFC && start < 0.0f) {
                start = gPhysicsTime;
            }
            if (fFC == 2 && !b20) {
                b20 = 1;
                Play(s1C);
            }
            if (f100) {
                layout->PauseAnim(fF4);
                state = 2;
            }
            break;
        case 2:
            if (b9) {
                layout->Resume(fF4);
                Play(s24);
                state = 3;
            }
            break;
        case 3:
            if (f104) {
                layout->PauseAnim(fF4);
                state = 4;
            }
            break;
        case 4:
            break;
        }
        layout->Update();
    }
};

}  // namespace

#endif
