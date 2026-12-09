// Sound dashboard (0x8020BCE4-0x8020C140): a debug overlay listing sample volumes, with keys to pick
// and adjust them and write sounds.txt. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"

#include "game/soundsample.h"
#include "game/strcopy.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);  // debug print
s32 CreateFileFromName(const char* name);       // create
void FilePrintf(s32 fd, const char* fmt, ...);  // file printf
void FileClose(s32* fd);                       // close
int GetSoundSampleCount(void);
SoundSample* GetSoundSample(int i);
void fn_802E6B38(int i, char* buf);
void BeginUIText(void);
void EndUITextDraw(void);
void fn_80238A74(int x, int y, const char* text, u32 color);
void DrawUIRect(int x0, int y0, int x1, int y1, u32 color);
}


static inline int Half(int x) { return x / 2; }

u32 lbl_8055EE20 = ARGB(0x7F, 0, 0, 0);
s32 gSoundDashPage;  // page
s32 gSoundDashSelection;  // selection

extern "C" {

void SaveSoundSampleData(void) {
    s32 fd = CreateFileFromName("sounds.txt");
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

int HandleSoundControlInput(int key) {
    switch (key) {
    case 'm':
        gSoundDashPage = !gSoundDashPage;
        return 1;
    case 0x128:
        if (!gSoundDashPage) {
            int last = GetSoundSampleCount() - 1;
            gSoundDashSelection = last < gSoundDashSelection + 1 ? last : gSoundDashSelection + 1;
            return 1;
        }
        break;
    case 0x126:
        if (!gSoundDashPage) {
            int n = gSoundDashSelection - 1;
            gSoundDashSelection = n < 0 ? 0 : n;
            return 1;
        }
        break;
    case 0x125:
        if (!gSoundDashPage) {
            int sel = gSoundDashSelection;
            if (sel < GetSoundSampleCount()) {
                SoundSample* s = GetSoundSample(sel);
                f32 v = s->volume - 0.01f;
                s->volume = v > 0.0f ? v : 0.0f;
                return 1;
            }
        }
        break;
    case 0x127:
        if (!gSoundDashPage) {
            int sel = gSoundDashSelection;
            if (sel < GetSoundSampleCount()) {
                SoundSample* s = GetSoundSample(sel);
                f32 v = 0.01f + s->volume;
                s->volume = v < 2.0f ? v : 2.0f;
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

// The target computes `i / 2` again for the row after the sample call.
#pragma push
#pragma opt_common_subs off
void DrawSoundDashMenu(void) {
    BeginUIText();
    fn_80238A74(12, 12, "SOUND DASH", 0xFF2D2DC8);
    int i;
    if (gSoundDashPage == 1) {
        DrawUIRect(7, 7, 350, 448, 0x8C000000);
        for (i = 0; i < 32; i++) {
            char buf[0x110];
            int y;
            int x;
            fn_802E6B38(i, buf);
            {
                int col = i / 16;
                int row = i % 16;
                fn_80238A74(col ? 290 : 20, row * 14 + 26, buf, 0xFFFFFF00);
            }
        }
    } else if (gSoundDashPage == 0) {
        int k;
        DrawUIRect(7, 7, 300, 448, 0x8C000000);
        i = GetSoundSampleCount() * 2;
        for (k = 0; k < i; k++) {
            char buf[64];
            SoundSample* s = GetSoundSample(k / 2);
            int row;
            int col = k % 2;
            row = k / 2;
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
            fn_80238A74(col ? 240 : 20, row * 14 + 26, buf, color);
        }
    }
    EndUITextDraw();
}
#pragma pop

}  // extern "C"
