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
#include "game/difficulty.h"
#include "game/valuebinding.h"

namespace {

// Shared state for challenge results screens (ringchal, crushmaster, zone).
struct ResultsScreen {
    // Results step: 0 off, 1 bonus, 2 grade shown (waits for X), 3 to the final score, 4 done; Reset sets 0.
    s32 state;               // offset 0x0
    // -1 until the time bonus starts, then the physics time it started; a skip in its first second sets it 1 s back.
    f32 start;               // offset 0x4
    // After the results delay, allows the race overlay to draw. A bonus skip or the time-left event clears it.
    u8 accept_skip;                   // offset 0x8
    // Set by X when results can continue. In state 2 the update resumes the animation, plays the sound and enters 3.
    u8 continue_pressed;                   // offset 0x9
    u8 padA[2];
    // The results animation (an ArtAnimManager) made on open by zone, crush and ring results; 0 when unloaded.
    ArtAnimManager* layout;  // offset 0xC
    // Set when skipping the time bonus. Hides the time left and bonus title and prevents a second skip.
    u8 noBonus;              // offset 0x10
    u8 pad11[3];

    // The key handler reads the state through it once and directly afterwards,
    // so the field is loaded twice.
    int Active(void) const { return state != 0; }
    // Allows continuation only in results state 2, excluding the other states that Active accepts.
    int CanContinue(void) const { return state == 2; }
};

// Sound cues, score text and animation controls shared by the ring and crush challenges.
struct ChallengeResults : ResultsScreen {
    // Opening ring or crush cue for a positive bonus. Skipping the count stops it during the first second.
    GameSound* sBonus;    // offset 0x14
    // Alternate opening cue for a zero or negative bonus. The score test is independent of the timeout message.
    GameSound* sNoBonus;  // offset 0x18
    // At time bonus event 2, requests the second challenge cue once per reset. The latch is set before playback.
    GameSound* result_sound;       // offset 0x1C
    // Latch for result_sound: Reset clears it; UpdateScore sets it at time bonus signal 2 and plays the sound once.
    u8 result_sound_played;            // offset 0x20
    u8 pad21[3];
    // Continue resumes the finish animation at the grade pause and requests the shared cue if the sound exists.
    GameSound* transition_sound;       // offset 0x24
    // Played if idle when the finish sequence starts with empty timeout text, regardless of the numerical grade.
    GameSound* levelup_sound;       // offset 0x28
    // A nonempty timeout message requests this idle voice before the separate bonus cue is chosen.
    GameSound* timeout_sound;       // offset 0x2C
    // Text bound to kill_score for crush and ring_score for rings. Each update formats the count before any time bonus.
    char countText[0x14];   // offset 0x30
    // The layout starts with 50 as sample text. Updates show the bonus earned so far as the remaining time falls.
    char timeBonus[0x14];   // offset 0x44
    // Localized time bonus heading for the results layout. Crush and ring challenges clear it when noBonus is set.
    char bonusTitle[0x14];  // offset 0x58
    // Score text, bound as "final_score": "150" as a sample, then UpdateScore formats the score with the bonus.
    char finalScore[0x14];  // offset 0x6C
    // Grade text, bound as "grade": UpdateScore copies the grade's display name (9 chars at most) or "-".
    char grade[0xA];        // offset 0x80
    // Bound as "final_score_no_time_bonus": "100" as a sample, then UpdateScore formats score - bonus.
    char noBonusScore[0x14];  // offset 0x8A
    // Formatted time bonus still to count. Both challenge updates clear the text when noBonus is set.
    char timeLeft[0x14];    // offset 0x9E
    // First line of the localized completion message. Both challenge modes clear it on timeout.
    char challenge_complete_1[0x14];         // offset 0xB2
    // Second completion line, bound separately as challenge_complete_2 and cleared along with the first on timeout.
    char challenge_complete_2[0x14];         // offset 0xC6
    // At scoring start, nonempty text selects timeout, otherwise level-up. Only an existing idle sound plays.
    char outOfTimeText[0x14];  // offset 0xDA
    u8 padEE[2];
    // Difficulty level + 1 (BindChallengeResults): the group the finish file's pr_scorebar.mod draws (group_mapping).
    s32 difficulty_level;   // offset 0xF0
    // The finish file's animation (BindChallengeResults, from layout->Add); UpdateScore starts, pauses, resumes it.
    s32 finish_animation;   // offset 0xF4
    // Finish file signal on #time_left, 1 from hide_race_dashboard on; once set, UpdateScore clears accept_skip.
    s32 time_left_event;   // offset 0xF8
    // Finish file signal on #time_bonus: 1 at the tally start, 2 at its end; 1 starts the skip clock, 2 the result cue.
    s32 time_bonus_event;   // offset 0xFC
    // Finish file signal on #grade, 1 at animation_end; UpdateScore then pauses at the grade (state 2) for continue.
    s32 grade_event;  // offset 0x100
    // Finish file signal on #final_score, 1 at departure_end; after continue, UpdateScore holds there (state 4).
    s32 final_score_event;  // offset 0x104

    // Resets score events and skip controls, stops any layout animation and requests that the results sounds stop.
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

    // Deletes and clears the layout and each of the six results sounds if present.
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

    // Requests playback only when the sound pointer is non-null.
    static void Play(GameSound* s) {
        if (s) {
            s->Play();
        }
    }

    // Skips the time bonus in its first second: jumps the layout to its end and stops the scoring sounds.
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

    // Formats both scores and the grade, pauses at the grade until continue, then holds at the final score.
    void UpdateScore(int score, int bonus) {
        FormatIntegerBuffer(finalScore, 0x14, score);
        FormatIntegerBuffer(noBonusScore, 0x14, score - bonus);
        int g = FindGradeForScore(score);
        if (g != -1) {
            SafeStrCopy(grade, GetGradeDisplayName(g), 0xA);
        } else {
            SafeStrCopy(grade, "-", 0xA);
        }
        if (time_left_event) {
            accept_skip = 0;
        }
        switch (state) {
        case 0:
            layout->Start(finish_animation);
            if (strlen(outOfTimeText)) {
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

// Starts with no layout and no sounds, and fills each text buffer, countText through outOfTimeText, with "000".
inline void InitChallengeResults(ChallengeResults* result) {
    result->layout = 0;
    result->sBonus = 0;
    result->sNoBonus = 0;
    result->result_sound = 0;
    result->transition_sound = 0;
    result->levelup_sound = 0;
    result->timeout_sound = 0;
    memset(result->countText, '0', 3);
    result->countText[3] = 0;
    memset(result->timeBonus, '0', 3);
    result->timeBonus[3] = 0;
    memset(result->bonusTitle, '0', 3);
    result->bonusTitle[3] = 0;
    memset(result->finalScore, '0', 3);
    result->finalScore[3] = 0;
    memset(result->grade, '0', 3);
    result->grade[3] = 0;
    memset(result->noBonusScore, '0', 3);
    result->noBonusScore[3] = 0;
    memset(result->timeLeft, '0', 3);
    result->timeLeft[3] = 0;
    memset(result->challenge_complete_1, '0', 3);
    result->challenge_complete_1[3] = 0;
    memset(result->challenge_complete_2, '0', 3);
    result->challenge_complete_2[3] = 0;
    memset(result->outOfTimeText, '0', 3);
    result->outOfTimeText[3] = 0;
}

// Binds the result texts, events and difficulty_level to the finish animation, which result->layout adds. The
// sample texts are set first. Result names its score key (ScoreKey) and animation file (FinishFile).
template <class Result>
inline void BindChallengeResults(Result* result) {
    ValueBinding bindings[16] = {
        MakeIntCmd("time_left", &result->time_left_event),
        MakeIntCmd("time_bonus", &result->time_bonus_event),
        MakeIntCmd("grade", &result->grade_event),
        MakeIntCmd("final_score", &result->final_score_event),
        CreateCommandWithText(result->ScoreKey(), result->countText),
        CreateCommandWithText("time_bonus", result->timeBonus),
        CreateCommandWithText("time_bonus_title_caps", result->bonusTitle),
        CreateCommandWithText("final_score", result->finalScore),
        CreateCommandWithText("grade", result->grade),
        CreateCommandWithText("final_score_no_time_bonus", result->noBonusScore),
        CreateCommandWithText("time_left", result->timeLeft),
        CreateCommandWithText("challenge_complete_1", result->challenge_complete_1),
        CreateCommandWithText("challenge_complete_2", result->challenge_complete_2),
        CreateCommandWithText("out_of_time_message", result->outOfTimeText),
        MakeModelIntCmd("difficulty_level", &result->difficulty_level),
        gBindingEnd,
    };
    SafeStrCopy(result->noBonusScore, "100", 0x14);
    SafeStrCopy(result->timeBonus, "50", 0x14);
    SafeStrCopy(result->finalScore, "150", 0x14);
    FormatTime(result->timeLeft, 0x14, 2, 75.0f);
    result->difficulty_level = GetDifficultyLevel() + 1;
    result->finish_animation = result->layout->Add(result->FinishFile(), bindings);
}

}  // namespace

#endif
