// Sound dashboard: a debug overlay listing sample volumes, with keys to pick
// and adjust them and write sounds.txt.
// Titled "SOUND DASH". Talks to: voicesnd, spu, file, uitext.
#include <stdio.h>
#include "game/common.h"
#include "game/mathutil.h"
#include "game/uitext.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"

#include "game/soundsample.h"
#include "game/strcopy.h"
#include "game/keycode.h"
#include "game/floatops.h"
#include "game/file.h"
#include "game/spu.h"
#include "game/sounddash.h"
#include "game/voicesnd.h"



s32 gSoundDashPage;  // page
s32 gSoundDashSelection;  // selection

// Writes sounds.txt as a "tabular samples" table with a name and volume (%1.2f) row for each sound sample; prints
// "can't write to sounds.txt" if the file cannot be created.
void SaveSoundSampleData(void) {
    int fd = CreateFileFromName("sounds.txt");
    if (fd != -1) {
        int i;
        FilePrintf(fd, "tabular samples\r\n");
        FilePrintf(fd, "\tname\t\t\tvolume\r\n");
        FilePrintf(fd, ";\t----\t\t\t------\r\n");
        for (i = 0; i < GetSoundSampleCount(); i++) {
            SoundSample* s = GetSoundSample(i);
            FilePrintf(fd, "\t%s\t\t%1.2f\r\n", s->name, s->volume);
        }
        FilePrintf(fd, "end\r\n\r\nend\r\n");
        FileClose(&fd);
    } else {
        DebugPrint("can't write to sounds.txt");
    }
}

// Sound dash keys: 'm' switches between the sample page (0) and the voice page; on the sample page up and down move
// gSoundDashSelection, left and right change that sample's volume by 0.01 (kept within 0 to 2) and 'S' writes
// sounds.txt. Returns 1 for a key it used.
int HandleSoundControlInput(int key) {
    switch (key) {
    case 'm':
        gSoundDashPage = !gSoundDashPage;
        return 1;
    case kKeyDown:
        if (!gSoundDashPage) {
            int last = GetSoundSampleCount() - 1;
            gSoundDashSelection = last < gSoundDashSelection + 1 ? last : gSoundDashSelection + 1;
            return 1;
        }
        break;
    case kKeyUp:
        if (!gSoundDashPage) {
            int n = gSoundDashSelection - 1;
            gSoundDashSelection = MaxI(0, n);
            return 1;
        }
        break;
    case kKeyLeft:
        if (!gSoundDashPage) {
            int sel = gSoundDashSelection;
            if (sel < GetSoundSampleCount()) {
                SoundSample* s = GetSoundSample(sel);
                f32 v = s->volume - 0.01f;
                s->volume = MaxF(v, 0.0f);
                return 1;
            }
        }
        break;
    case kKeyRight:
        if (!gSoundDashPage) {
            int sel = gSoundDashSelection;
            if (sel < GetSoundSampleCount()) {
                SoundSample* s = GetSoundSample(sel);
                f32 v = s->volume + 0.01f;
                s->volume = MinF(v, 2.0f);
                return 1;
            }
        }
        break;
    case 'S':
        if (!gSoundDashPage) {
            DebugPrint("writing sounds.txt...");
            SaveSoundSampleData();
            return 1;
        }
        break;
    }
    return 0;
}

// Draws "SOUND DASH" over a dark box: on page 1 the status line of each of the 32 voices in two columns, on page 0
// each sample's name and volume, the gSoundDashSelection row in the title's colour.
void DrawSoundDashMenu(void) {
    BeginUIText();
    DrawUIText(12, 12, "SOUND DASH", 0xFF2D2DC8);
    int i;
    if (gSoundDashPage == 1) {
        DrawUIRect(7, 7, 350, 448, 0x8C000000);
        for (i = 0; i < 32; i++) {
            char buf[0x110];
            SpuFormatVoiceStatus(i, buf);
            int col = i / 16;
            int row = i % 16;
            DrawUIText(col ? 290 : 20, row * 14 + 26, buf, 0xFFFFFF00);
        }
    } else if (gSoundDashPage == 0) {
        int k;
        DrawUIRect(7, 7, 300, 448, 0x8C000000);
        i = GetSoundSampleCount() * 2;
        for (k = 0; k < i; k++) {
            char buf[64];
            SoundSample* s = GetSoundSample(k / 2);
            s32 row = k / 2L;
            int col = k % 2;
            u32 color;
            if (col == 0) {
                SafeStrCopy(buf, s->name, sizeof(buf));
            } else {
                sprintf(buf, "%1.2f", s->volume);
            }
            color = 0xFFFFFF00;
            if (row == gSoundDashSelection) {
                color = 0xFF2D2DC8;
            }
            DrawUIText(col ? 240 : 20, row * 14 + 26, buf, color);
        }
    }
    EndUITextDraw();
}
