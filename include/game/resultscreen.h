#ifndef GAME_RESULTSCREEN_H
#define GAME_RESULTSCREEN_H

// Shared post-event grade/results screen helper (used by ringchal, crushmaster, and zone).
#include <string.h>
#include "game/physics.h"
#include "game/artplayer.h"
#include "game/stopsound.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/locale.h"
#include "game/strcopy.h"

namespace {

// Shared state for challenge results screens (ringchal, crushmaster, zone). Names unconfirmed.
struct ResultsScreen {
    s32 state;               // offset 0x0
    f32 start;               // offset 0x4
    u8 accept_skip;                   // offset 0x8
    u8 continue_pressed;                   // offset 0x9
    u8 padA[2];
    ArtAnimManager* layout;  // offset 0xC
    u8 noBonus;              // offset 0x10
    u8 pad11[3];

    // Accessor name unproven. The key handler reads the state through it once and directly afterwards,
    // so the field is loaded twice.
    int Active(void) const { return state != 0; }
    int CanContinue(void) const { return state == 2; }
};

// Sound cues, score text and animation controls shared by the ring and crush challenges.
struct ChallengeResults : ResultsScreen {
    GameSound* sBonus;    // offset 0x14
    GameSound* sNoBonus;  // offset 0x18
    GameSound* result_sound;       // offset 0x1C
    u8 result_sound_played;            // offset 0x20
    u8 pad21[3];
    GameSound* transition_sound;       // offset 0x24
    GameSound* levelup_sound;       // offset 0x28
    GameSound* timeout_sound;       // offset 0x2C
    char countText[0x14];   // offset 0x30
    char timeLeft[0x14];    // offset 0x44
    char bonusTitle[0x14];  // offset 0x58
    char finalScore[0x14];  // offset 0x6C
    char grade[0xA];        // offset 0x80
    char noBonusScore[0x14];  // offset 0x8A
    char timeBonus[0x14];   // offset 0x9E
    char challenge_complete_1[0x14];         // offset 0xB2
    char challenge_complete_2[0x14];         // offset 0xC6
    char complete[0x14];    // offset 0xDA
    u8 padEE[2];
    s32 difficulty_level;   // offset 0xF0
    s32 finish_animation;   // offset 0xF4
    s32 time_left_event;   // offset 0xF8
    s32 time_bonus_event;   // offset 0xFC
    s32 grade_event;  // offset 0x100
    s32 final_score_event;  // offset 0x104

    void Reset(void) {
        state = 0;
        start = -1.0f;
        accept_skip = 1;
        continue_pressed = 0;
        noBonus = 0;
        time_left_event = 0;
        time_bonus_event = 0;
        grade_event = 0;
        final_score_event = 0;
        if (layout) {
            layout->StopAll();
        }
        StopSound(sBonus);
        StopSound(sNoBonus);
        StopSound(result_sound);
        result_sound_played = 0;
        StopSound(transition_sound);
        StopSound(levelup_sound);
        StopSound(timeout_sound);
    }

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
        if (result_sound) {
            delete result_sound;
            result_sound = 0;
        }
        if (transition_sound) {
            delete transition_sound;
            transition_sound = 0;
        }
        if (levelup_sound) {
            delete levelup_sound;
            levelup_sound = 0;
        }
        if (timeout_sound) {
            delete timeout_sound;
            timeout_sound = 0;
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
            StopSound(levelup_sound);
            StopSound(timeout_sound);
            start = gPhysicsTime - 1.0f;
            accept_skip = 0;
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
        if (time_left_event) {
            accept_skip = 0;
        }
        switch (state) {
        case 0:
            layout->Start(finish_animation);
            if (strlen(complete)) {
                PlayIdle(timeout_sound);
            } else {
                PlayIdle(levelup_sound);
            }
            if (bonus > 0) {
                Play(sBonus);
            } else {
                Play(sNoBonus);
            }
            state = 1;
            break;
        case 1:
            if (time_bonus_event && start < 0.0f) {
                start = gPhysicsTime;
            }
            if (time_bonus_event == 2 && !result_sound_played) {
                result_sound_played = 1;
                Play(result_sound);
            }
            if (grade_event) {
                layout->PauseAnim(finish_animation);
                state = 2;
            }
            break;
        case 2:
            if (continue_pressed) {
                layout->Resume(finish_animation);
                Play(transition_sound);
                state = 3;
            }
            break;
        case 3:
            if (final_score_event) {
                layout->PauseAnim(finish_animation);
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
