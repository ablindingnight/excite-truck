// Unused: the SOUND DASH debug screen would let a developer adjust individual sound samples.
// The game never opens this screen. The player has a separate volume menu.
// The sample page would list names and volumes. The voice page would have no status text.
// Talks to: gameloop, voicesnd, spu, file, uitext.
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

// Unused: would try to save the sample names and volumes to sounds.txt, with two decimal places per volume.
// The game has nowhere to write a file with this plain name, so the attempt would fail silently.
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

// Unused: 'm' would switch pages without changing the selection. Only the sample page would use
// the arrows and 'S'. Up and Down would move the highlight, stopping at either end. Left and Right
// would lower or raise the selected volume by 0.01, down to 0 or up to 2. 'S' would try to save the list.
// The screen would report whether it used the key.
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

// Unused: would draw the title and a dark box, highlighting the chosen sample in the title colour.
// The other page would lay out 32 voices in two columns, but each voice supplies an empty line.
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
