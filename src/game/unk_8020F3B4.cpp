#include "game/common.h"
#include "game/moduletag.h"
// Code 0x8020F3B4-0x802114F4, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020F3B4_.c), where its functions match exactly. Unit name is provisional.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
  
#include "game/gart.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/strcopy.h"
// Fixed list with its storage inline: two instances, each its own class (their weak dtors are distinct).
struct Unk_804900AC {
    Unk_804900AC(void) {
        m_entries = m_storage;
        m_capacity = 0x80;
        m_count = 0;
    }
    ~Unk_804900AC(void) {
        if (this != 0) {
            m_entries = 0;
            m_count = 0;
            m_capacity = 0;
        }
    }
    long *m_entries;
    long m_count;
    long m_capacity;
    long m_storage[0x80];
};
struct Unk_804902C4 {
    Unk_804902C4(void) {
        m_entries = m_storage;
        m_capacity = 0x80;
        m_count = 0;
    }
    ~Unk_804902C4(void) {
        if (this != 0) {
            m_entries = 0;
            m_count = 0;
            m_capacity = 0;
        }
    }
    long *m_entries;
    long m_count;
    long m_capacity;
    long m_storage[0x80];
};
extern "C" {
extern Unk_804900AC gTrackMusicSongs;
extern void SafeSprintf(void *, ...);
extern unsigned char gRaceMusicLoaded;
extern unsigned char gPostRaceMusicLoaded;
extern unsigned char gPreRaceMusicLoaded;
extern char gTrackMusicSaveData[0x6400];
extern long SetAllTrackMusic(long, long);
extern Unk_804902C4 gTrackMusicShuffle;
extern long gTrackMusicShuffleIndex;
extern long gTrackMusicGoalLineSound;
extern long gTrackMusicLayout;
extern long GetPhysicsRaceOpts();
extern void SetMp3Volume(float vol);
extern long GetMp3TrackCount(void);
extern void WaitForMp3TrackAbort();
extern long ClearMp3TrackRequest();
/* Initialised .sdata (0x8055B650-0x8055B661): the two menu songs, the current and the saved song (-1 = none)
   and the music-on flag. */
const char *gPostRaceMusicName = "mus_postrace";
const char *gPreRaceMusicName = "mus_prerace";
long gTrackMusicIndex = -1;
long gTrackMusicPrevIndex = -1;
unsigned char gTrackMusicMuted = 1;

long fn_8020F3B4(long slot) { return -1; }
 
// Builds a song's stream file name ("<name>.mp3") in buf.
long FormatMp3FileName(long arg0, long arg1, long arg2) {
    long result = arg1;
    SafeSprintf((void *)arg1, arg2, "%s.mp3", arg0);
    return result;
}
 
// Builds a song's description file name ("<name>.sng") in buf.
long FormatSongFileName(long arg0, long arg1, long arg2) {
    long result = arg1;
    SafeSprintf((void *)arg1, arg2, "%s.sng", arg0);
    return result;
}

extern char gRaceSongName[0x40];
extern int IsResourceSetLoaded(const char *name);
extern void WaitForResourceSet(const char *name);
extern void LoadMp3Resource(int slot, const char *name);
extern void DebugPrint(const char *, ...);

void LoadTrackMusicFiles(void) {
    char buf[0x40];
    if (!gRaceMusicLoaded && IsResourceSetLoaded((const char *)FormatSongFileName((long)gRaceSongName, (long)buf, sizeof(buf)))) {
        WaitForResourceSet((const char *)FormatSongFileName((long)gRaceSongName, (long)buf, sizeof(buf)));
        LoadMp3Resource(0, (const char *)FormatMp3FileName((long)gRaceSongName, (long)buf, sizeof(buf)));
        DebugPrint("Tried to load %s!", buf);
        gRaceMusicLoaded = 1;
    }
    if (!gPostRaceMusicLoaded && IsResourceSetLoaded((const char *)FormatSongFileName((long)gPostRaceMusicName, (long)buf, sizeof(buf)))) {
        WaitForResourceSet((const char *)FormatSongFileName((long)gPostRaceMusicName, (long)buf, sizeof(buf)));
        LoadMp3Resource(1, (const char *)FormatMp3FileName((long)gPostRaceMusicName, (long)buf, sizeof(buf)));
        DebugPrint("Tried to load %s!", buf);
        gPostRaceMusicLoaded = 1;
    }
    if (!gPreRaceMusicLoaded && IsResourceSetLoaded((const char *)FormatSongFileName((long)gPreRaceMusicName, (long)buf, sizeof(buf)))) {
        WaitForResourceSet((const char *)FormatSongFileName((long)gPreRaceMusicName, (long)buf, sizeof(buf)));
        LoadMp3Resource(2, (const char *)FormatMp3FileName((long)gPreRaceMusicName, (long)buf, sizeof(buf)));
        DebugPrint("Tried to load %s!", buf);
        gPreRaceMusicLoaded = 1;
    }
}

void MarkRaceMusicLoaded(void) {
    gPreRaceMusicLoaded = 1;
    gPostRaceMusicLoaded = 1;
    gRaceMusicLoaded = 1;
}
 
void ClearRaceMusicLoaded(void) {
    gPreRaceMusicLoaded = 0;
    gPostRaceMusicLoaded = 0;
    gRaceMusicLoaded = 0;
}
 
void *GetTrackMusicEntries(long arg0) {
    long offset = (arg0 << 6) * 100;
    return (void *)((char *)&gTrackMusicSaveData + offset);
}

extern void *memset(void *, int, unsigned long);
long SetAllTrackMusic(long arg0, long arg1) {
    long i;
    char *ptr;

    ptr = (char *)GetTrackMusicEntries(arg1);
    memset(ptr, 0, 0x1900);
    for (i = 0; i < 64; i++) {
        *(long *)(ptr + i * 100) = arg0;
    }
#ifndef __MWERKS__
    /* PORT: retail falls off the end with r3 = memset's result (ptr); no caller uses it. */
    return (long)ptr;
#endif
}
 
void fn_8020F6E0(int arg0, int arg1) {
    if (arg1 != 0) {
        return;
    }
    SetAllTrackMusic(0, arg0);
}
 
long fn_8020F6F8(void) {
    return GetMp3TrackCount();
}
 
long NextRandomSong(void) {
    long value = gTrackMusicShuffle.m_entries[gTrackMusicShuffleIndex];
    gTrackMusicShuffleIndex = (gTrackMusicShuffleIndex + 1) % gTrackMusicShuffle.m_count;
    return value;
}

extern long RandomInt(long seed, long range);

/* Helper name unproven */
static inline void ShuffleEntry(long i) {
    long index = RandomInt(6, gTrackMusicShuffle.m_count);
    long *e = gTrackMusicShuffle.m_entries;
    long *from = &e[i];
    long *to = &e[index];
    long temp = *from;
    *from = *to;
    *to = temp;
}

void ShuffleTrackMusic(void) {
    long count = gTrackMusicSongs.m_count;
    long i;
    gTrackMusicShuffle.m_count = 0;
    if (count == 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        long *slot = &gTrackMusicShuffle.m_entries[gTrackMusicShuffle.m_count++];
        *slot = i;
    }
    for (i = 0; i < gTrackMusicShuffle.m_count; i++) {
        ShuffleEntry(i);
    }
    gTrackMusicShuffleIndex = 0;
}

extern long GetMp3TrackName(long index);
void LoadTrackMusicSongs(void) {
    long cap = gTrackMusicSongs.m_capacity;
    long n;
    long i;
    gTrackMusicSongs.m_count = 0;
    n = GetMp3TrackCount();
    if (cap < n) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        gTrackMusicSongs.m_entries[gTrackMusicSongs.m_count++] = GetMp3TrackName(i);
    }
    ShuffleTrackMusic();
}

}  // extern "C"
long IdentGetCurrentSlot(void);
extern "C" {
extern int strcasecmp(const char *, const char *);
extern int strncasecmp(const char *, const char *, unsigned long);
long FindFreeTrackMusicEntry(void) {
    char *e = (char *)GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    for (i = 0; i < 64; e += 100, i++) {
        if (e[4] == 0) {
            return i;
        }
    }
    return 0;
}

void *FindTrackMusicEntry(const char *name) {
    char *e;
    char *base = (char *)GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    e = base;
    for (i = 0; i < 64; e += 100, i++) {
        if (strcasecmp(e + 4, name) == 0) {
            return base + i * 100;
        }
    }
    return base + FindFreeTrackMusicEntry() * 100;
}

long FindSongIndex(const char *name) {
    long i;
    for (i = 0; i < gTrackMusicSongs.m_count; i++) {
        if (strncasecmp(((char **)gTrackMusicSongs.m_entries)[i], name, 0x3F) == 0) {
            return i;
        }
    }
    return fn_8020F3B4(0);
}

long GetContestSongName(const char *name) {
    long *p = (long *)FindTrackMusicEntry(name);
    if (p != 0) {
        if (*p == 0) {
            return 0;
        }
        if (*p == 1) {
            return gTrackMusicSongs.m_entries[NextRandomSong()];
        }
        return (long)(p + 9);
    }
    return 0;
}

long GetContestSongIndex(const char *name) {
    const char *found;
    if (gTrackMusicSongs.m_count == 0) {
        return fn_8020F3B4(0);
    } else if ((found = (const char *)GetContestSongName(name)) != 0) {
        return FindSongIndex(found);
    } else {
        return fn_8020F3B4(0);
    }
}

extern long gTrackMusicSongCount;
extern long gTrackMusicSelection;
extern long gTrackMusicPage;
extern long gTrackMusicPageCount;
extern void *GetEvent__Fi(long);
extern long RequestMp3Abort(void);
extern void DebugPrint(const char *, ...);
}  // extern "C"
// The current event's info object (event + 0x20); slot 0x18 looks up a string by key.
class EventInfo {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual const char *GetString(const char *key, const char *fallback);
};

extern "C" void SelectEventTrackMusic(void) {
    EventInfo *object = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
    const char *name = object->GetString("name", "invalid_contest");
    long idx = GetContestSongIndex(name);
    if (idx >= 0 && idx < gTrackMusicSongs.m_count) {
        DebugPrint("TrackMusic: Found song %d (%s) for event %s", idx, ((char **)gTrackMusicSongs.m_entries)[idx], name);
    }
    if (idx == fn_8020F3B4(0) && gTrackMusicIndex == fn_8020F3B4(1)) {
        idx = fn_8020F3B4(1);
    }
    if (idx == fn_8020F3B4(0) && gTrackMusicIndex == fn_8020F3B4(2)) {
        idx = fn_8020F3B4(2);
    }
    if (gTrackMusicIndex != -1 && gTrackMusicIndex != idx) {
        RequestMp3Abort();
    }
    gTrackMusicIndex = idx;
}
extern "C" {

extern char *strncpy(char *, const char *, unsigned long);
void SetTrackMusicEntry(long arg0, const char *label, const char *name) {
    long *e = (long *)FindTrackMusicEntry(name);
    memset(e, 0, 4);
    e[0] = arg0;
    strncpy((char *)e + 0x24, label, 0x3F);
    SafeStrCopy((char *)e + 4, name, 0x20);
}

void ApplyTrackMusicSelection(void) {
    ClearMp3TrackRequest();
    RequestMp3Abort();
    if (gTrackMusicSelection == -2) {
        gTrackMusicIndex = fn_8020F3B4(0);
    } else if (gTrackMusicSelection == -1) {
        gTrackMusicIndex = NextRandomSong();
    } else {
        gTrackMusicIndex = gTrackMusicSelection + gTrackMusicPage * 10;
    }
}
void ChangeTrackMusicPage(long dir) {
    long sel = gTrackMusicSelection;
    long page;
    long count;
    if (sel == -2 && gTrackMusicSongCount > 0) {
        if (dir == 1) {
            gTrackMusicSelection = -1;
            ApplyTrackMusicSelection();
        }
        return;
    }
    if (sel == -1) {
        if (dir == -1) {
            gTrackMusicSelection = -2;
            ApplyTrackMusicSelection();
        }
        return;
    }
    {
        long old = gTrackMusicPage;
        page = MinI(MaxI(old + dir, 0), gTrackMusicPageCount - 1);
        gTrackMusicPage = page;
        count = gTrackMusicSongCount;
        if (old == page) {
            return;
        }
    }
    if (count == 0) {
        gTrackMusicSelection = -2;
    } else if (sel >= 0 && sel + page * 10 >= count) {
        gTrackMusicSelection = (count - 1) % 10;
    }
    if (gTrackMusicSelection >= 0) {
        ApplyTrackMusicSelection();
    }
}

void ChangeTrackMusicSelection(long arg0) {
    long old = gTrackMusicSelection;
    long value = gTrackMusicSongCount;
    long digit;
    if (value == 0) gTrackMusicSelection = -2;
    else {
        digit = 9;
        if ((gTrackMusicPage + 1) * 10 >= value) digit = (value - 1) % 10;
        if (old == -2) { if (arg0 == 1) gTrackMusicSelection = 0; }
        else if (old == -1) { if (arg0 == 1) gTrackMusicSelection = 0; }
        else {
            gTrackMusicSelection += arg0;
            if (gTrackMusicSelection < 0) gTrackMusicSelection = -2;
            if (gTrackMusicSelection > digit) gTrackMusicSelection = digit;
        }
    }
    if (old != gTrackMusicSelection) ApplyTrackMusicSelection();
}

extern unsigned char gTrackMusicDefaultAll;
extern unsigned char gTrackMusicRandomAll;
}  // extern "C"
extern "C" void SaveTrackMusicChoice(void) {
    EventInfo *ev;
    ClearMp3TrackRequest();
    if (gTrackMusicSelection == -2) {
        ev = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
        SetTrackMusicEntry(0, "", ev->GetString("name", "invalid_contest"));
        if (gTrackMusicDefaultAll) {
            SetAllTrackMusic(0, IdentGetCurrentSlot());
        }
    } else if (gTrackMusicSelection == -1) {
        ev = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
        SetTrackMusicEntry(1, "", ev->GetString("name", "invalid_contest"));
        if (gTrackMusicRandomAll) {
            SetAllTrackMusic(1, IdentGetCurrentSlot());
        }
    } else {
        long idx = gTrackMusicSelection + gTrackMusicPage * 10;
        ev = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
        SetTrackMusicEntry(2, ((char **)gTrackMusicSongs.m_entries)[idx], ev->GetString("name", "invalid_contest"));
        gTrackMusicIndex = idx;
    }
}
extern "C" {

extern void DrawLayoutArtPart(void *, void *, long, long);
struct PanelPos {
    float x;
    float y;
    float z;
};

struct PanelBox {
    long color;     /* 0x00 */
    PanelPos pos;   /* 0x04 */
    float w;        /* 0x10 */
    float h;        /* 0x14 */
    long unk18;     /* 0x18 */
};

}  // extern "C"
// A UI widget; slot 0x18 returns its font.
// A text box from the layout (0x20 bytes); color at 0x18.
struct TextBox {
    long unk00;
    PanelPos pos;   /* 0x04 */
    float size;     /* 0x10 */
    long unk14;
    long color;     /* 0x18 */
    long unk1C;
};

class PanelWidget {
public:
    virtual ~PanelWidget(void) {}  // 0x08: the layout's destructor (ILayout); two slots on the PC Itanium ABI
    virtual TextBox *FindText(const char *name);
    virtual void vf10(void);
    virtual PanelBox *FindPane(const char *name);
    virtual gArtSet* GetFont(const char* set);  // Layout::FindSet: the panel's art set by name (gart.h)
};

extern "C" void DrawThreePartBar(PanelWidget *arg0, long arg1, long arg2, void *arg3) {
    PanelBox *src = (PanelBox *)arg3;
    PanelBox b;
    gArtSet* font;
    long i;

    if (arg0 == 0 || src == 0) return;
    {
        font = arg0->GetFont((const char*)arg1);  // retail leaves arg1 in r4
        i = 0;
        b = *src;
        do {
            long idx = arg2 + i;
            if (i == 1) {
                float right = GetPictureWidth(font, arg2 + 2);
                b.w = (src->w - GetPictureWidth(font, arg2)) - right;
            } else {
                b.w = GetPictureWidth(font, idx);
            }
            DrawLayoutArtPart(arg0, &b, arg1, idx);
            i++;
            b.pos.x += b.w;
        } while (i < 3);
    }
}
extern "C" {

 
extern void AddMemCardChunk(unsigned long, int, void *, unsigned long, void (*)(int));
}  // extern "C"
void IdentRegisterCallback(void (*cb)(int, int));  // ident.cpp
extern "C" {
void RegisterTrackMusicSaveData(void) {
    memset(&gTrackMusicSaveData, 0, 0x6400);
    AddMemCardChunk('Tmus', 0, gTrackMusicSaveData, 0x6400, 0);
    IdentRegisterCallback(&fn_8020F6E0);
}
 
extern long CreateSound2D(const char *, long);
extern long RequestMp3Abort(void);
extern long ClearMp3TrackRequest(void);
extern long gTrackMusicGoalLineSound;
void InitTrackMusic(void) {
    gTrackMusicGoalLineSound = CreateSound2D("goalline.sfx", 1);
    RequestMp3Abort();
    ClearMp3TrackRequest();
    SelectEventTrackMusic();
}
 
void fn_802103B8(void* a0) {
    MarkRaceMusicLoaded();
}

}  // extern "C"
#include "game/ilayout.h"

extern "C" void ShutdownTrackMusic(void) {
    SetMp3Volume(0.0f);
    ClearMp3TrackRequest();
    WaitForMp3TrackAbort();
    delete (ILayout *)gTrackMusicLayout;
    gTrackMusicLayout = 0;
    gTrackMusicIndex = -1;
    ClearRaceMusicLoaded();
    delete (ILayout *)gTrackMusicGoalLineSound;
    gTrackMusicGoalLineSound = 0;
}
extern "C" {
extern long IsReplayScreenActive__Fv(void);
extern int IsArenaDone(void);
extern unsigned char gTrackMusicSongCountChanged;
extern unsigned char gTrackMusicRequestSuppressionEnabled;
extern long gTrackMusicRequestWindowStartTime;
void ResetTrackMusic(void) {
    gTrackMusicMuted = 1;
    gTrackMusicSongCountChanged = 0;
    gTrackMusicRequestSuppressionEnabled = 0;
    gTrackMusicRequestWindowStartTime = 0;
    if (IsReplayScreenActive__Fv() == 0 && IsArenaDone() == 0 &&
        gTrackMusicIndex == fn_8020F3B4(1)) {
        gTrackMusicIndex = fn_8020F3B4(0);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    }
}

long HasTrackMusic(void) {
    return gTrackMusicIndex != -1;
}

long HasMp3Tracks(void) {
    return GetMp3TrackCount() > 0;
}

long HasNoTrackMusic(void) {
    return gTrackMusicIndex == -1;
}

 
void SetTrackMusicVolume(float volume) {
    SetMp3Volume(volume);
}

void SetTrackMusicMode(long arg0) {
    switch (arg0) {
    case 0:
        SetAllTrackMusic(0, IdentGetCurrentSlot());
        break;
    case 1:
        SetAllTrackMusic(1, IdentGetCurrentSlot());
        break;
    case 2:  /* an empty label: its jump to the end is the target's dead second b (which value is a guess) */
        break;
    }
}

long GetTrackMusicMode(void) {
    long mode = 3;
    long *e = (long *)GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    for (i = 0; i < 64; e = (long *)((char *)e + 100), i++) {
        if (mode == 3) {
            mode = e[0];
        } else if (e[0] != mode) {
            return 2;
        }
    }
    switch (mode) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return 2;
    }
    return 0;
}
 
extern long LoadOverlayLayout(const char *);
extern long AllocateVolumeHandle(const char *);
extern long FreeVolumeHandle(void *);
extern long fn_8000DA10(void);
extern long gTrackMusicLayout;
extern long gTrackMusicVolumeHandle;
extern long IsLoadingActive__Fv(void);
extern long GetMilliseconds(void);
extern long GetRequestedMp3Track(void);
extern void RequestMp3Track(long);
extern void EnableMp3(void);
extern void DisableMp3(void);
extern long gTrackMusicRequestWindowStartTime;

}  // extern "C"
extern "C" void UpdateTrackMusic(unsigned char arg0) {
    long count;
    long loading;
    long busy;
    long now;
    long inWindow;
    EventInfo *object;

    if (!gRaceMusicLoaded || !gPostRaceMusicLoaded || !gPreRaceMusicLoaded) {
        LoadTrackMusicFiles();
    }
    count = GetMp3TrackCount();
    if (count != gTrackMusicSongCount) {
        ClearMp3TrackRequest();
        LoadTrackMusicSongs();
        SelectEventTrackMusic();
        gTrackMusicSongCountChanged = 1;
    } else {
        gTrackMusicSongCountChanged = 0;
    }
    gTrackMusicSongCount = count;

    loading = 0;
    if (IsLoadingActive__Fv() && !IsReplayScreenActive__Fv()) {
        loading = 1;
    }
    busy = 1;
    if (!IsArenaDone() && !IsReplayScreenActive__Fv()) {
        busy = 0;
    }

    if (gTrackMusicIndex == -1) {
        return;
    }
    if (gTrackMusicIndex == fn_8020F3B4(0) && loading) {
        gTrackMusicIndex = fn_8020F3B4(2);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    } else if (gTrackMusicIndex == fn_8020F3B4(2) && !loading) {
        gTrackMusicIndex = fn_8020F3B4(0);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    } else if (gTrackMusicIndex == fn_8020F3B4(0) && busy) {
        gTrackMusicIndex = fn_8020F3B4(1);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    }

    inWindow = 0;
    if (gTrackMusicRequestSuppressionEnabled) {
        now = GetMilliseconds();
        if (now >= gTrackMusicRequestWindowStartTime && now < gTrackMusicRequestWindowStartTime + 4000) {
            inWindow = 1;
        }
    }
    if (GetRequestedMp3Track() == -1 && !inWindow) {
        RequestMp3Track(gTrackMusicIndex);
        EnableMp3();
        object = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
        if (*(long *)FindTrackMusicEntry(object->GetString("name", "invalid_contest")) == 1 &&
            gTrackMusicSongCount > 0) {
            gTrackMusicIndex = NextRandomSong();
        }
    }

    if (gTrackMusicMuted != arg0) {
        if (arg0) {
            DisableMp3();
        } else {
            EnableMp3();
        }
    }
    gTrackMusicMuted = arg0;
}
extern "C" {

void InitTrackMusicDash(void) {
    gTrackMusicLayout = LoadOverlayLayout("tmuslyt.val");
    gTrackMusicVolumeHandle = AllocateVolumeHandle("TrkMusDash");
}
 
}  // extern "C"
extern "C" void FreeTrackMusicDash(void) {
    FreeVolumeHandle(&gTrackMusicVolumeHandle);
    // Retail calls the layout's deleting destructor. Spelled as a delete through the real type: an explicit call of
    // the first slot on a view class only destroyed it on the PC (Itanium splits complete/deleting dtors).
    delete (ILayout *)gTrackMusicLayout;
    gTrackMusicLayout = 0;
}
extern "C" {
extern void *gTrackMusicKeyCallback;
extern void *gTrackMusicDrawCallback;
void SetTrackMusicCallbacks(void *arg0, void *arg1) {
    gTrackMusicKeyCallback = arg0;
    gTrackMusicDrawCallback = arg1;
}

struct CourseVec2 {
    float x;
    float y;
};

// The menu layout object, read fresh from its global at every use.
#define COURSE_LAYOUT ((PanelWidget *)gTrackMusicLayout)


}  // extern "C"
extern "C" void ResetTransformMatrix(void *);
extern "C" void SetRenderCamera(void *);
extern "C" void SetupCameraProjection(float, float, float);
extern "C" void DrawDashSolidRect(unsigned long, float, float, float, float);
extern "C" void FlushDashDrawing(void);
extern "C" void ResetTevAlpha(void);
extern "C" float GetUIPulse(int);
extern "C" float CalculateDashTextWidth(const char *, float);
extern "C" void DrawTextElementf(void *, const char *, ...);
extern "C" void DrawLayoutTextF(PanelWidget *, const char *, const char *, ...);
extern "C" void DrawTextElemDefault(void *);
extern "C" void DrawLayoutArtByName(PanelWidget *, const char *, const char *, int);
extern "C" unsigned long strlen(const char *);

// Draws the custom-course menu: a page of 10 names with their numbers, the cursor, the option buttons,
// the page counter and the page arrows.
/* Helper name unproven */
static inline long CourseHilite(float a) { return ((long)(255.0f * a) << 24) | 0xFFFF00; }
extern "C" void DrawTrackMusicMenu(void) {
    char camera[0x30];

    if (gTrackMusicDrawCallback != 0) {
        ((void (*)(void))gTrackMusicDrawCallback)();
    }
    ResetTransformMatrix(camera);
    SetRenderCamera(camera);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    DrawDashSolidRect(0x7F000000, (-428.0f), 241.0f, 855.0f, 482.0f);
    FlushDashDrawing();
    if (gTrackMusicLayout != 0) {
        CourseVec2 col;
        CourseVec2 step;
        CourseVec2 cursor;
        long hilite;
        TextBox *name;
        TextBox *num;
        TextBox *next;
        PanelBox *mark;
        long base;
        long i;

        DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", 0, COURSE_LAYOUT->FindPane("main_box"));
        hilite = CourseHilite(GetUIPulse(1));
        col.x = 0.0f;
        col.y = 0.0f;
        step.x = 0.0f;
        step.y = 0.0f;
        cursor.x = 0.0f;
        cursor.y = 0.0f;
        name = COURSE_LAYOUT->FindText("item0");
        num = COURSE_LAYOUT->FindText("num0");
        next = COURSE_LAYOUT->FindText("item1");
        if (name != 0 && num != 0 && next != 0) {
            col.x = num->pos.x - name->pos.x;
            col.y = num->pos.y - name->pos.y;
            step.x = next->pos.x - name->pos.x;
            step.y = next->pos.y - name->pos.y;
        }
        mark = COURSE_LAYOUT->FindPane("item0_box");
        if (mark != 0 && name != 0) {
            cursor.x = mark->pos.x - name->pos.x;
            cursor.y = mark->pos.y - name->pos.y;
        }
        base = gTrackMusicPage * 10;
        for (i = base; i < gTrackMusicSongs.m_count && i < base + 10; i++) {
            long row = i - base;
            TextBox nameBox;
            TextBox numBox;
            char buf[0xFF];
            nameBox = *name;
            nameBox.pos.x = nameBox.pos.x + step.x * (float)row;
            nameBox.pos.y = nameBox.pos.y + step.y * (float)row;
            numBox = *num;
            numBox.pos.x = nameBox.pos.x + col.x;
            numBox.pos.y = nameBox.pos.y + col.y;
            if (row == gTrackMusicSelection) {
                PanelBox *cur = COURSE_LAYOUT->FindPane("item0_box");
                if (cur != 0) {
                    PanelBox b;
                    b = *cur;
                    b.pos.x = nameBox.pos.x + cursor.x;
                    b.pos.y = nameBox.pos.y + cursor.y;
                    DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", 9, &b);
                }
                nameBox.color = hilite;
                numBox.color = hilite;
            }
            memset(buf, 0, sizeof(buf));
            strncpy(buf, ((char **)gTrackMusicSongs.m_entries)[i], sizeof(buf) - 1);
            while (strlen(buf) > 4 && CalculateDashTextWidth(buf, nameBox.size) > 385.0f) {
                buf[strlen(buf) - 1] = 0;
            }
            DrawTextElementf(&nameBox, "%s", buf);
            DrawTextElementf(&numBox, "%d.", i + 1);
        }
        {
            TextBox *opt = COURSE_LAYOUT->FindText("default_item");
            if (opt != 0) {
                long selected = 0;
                long style;
                TextBox box;
                if (gTrackMusicSelection == -2 && gTrackMusicDefaultAll == 0) {
                    selected = 1;
                }
                style = selected ? 3 : 6;
                DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", style, COURSE_LAYOUT->FindPane("default_box"));
                box = *opt;
                if (selected) {
                    box.color = hilite;
                }
                DrawTextElemDefault(&box);
            }
        }
        {
            TextBox *opt = COURSE_LAYOUT->FindText("default_all_item");
            if (opt != 0) {
                long selected = 0;
                long style;
                TextBox box;
                if (gTrackMusicSelection == -2 && gTrackMusicDefaultAll == 1) {
                    selected = 1;
                }
                style = selected ? 3 : 6;
                DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", style, COURSE_LAYOUT->FindPane("default_all_box"));
                box = *opt;
                if (selected) {
                    box.color = hilite;
                }
                DrawTextElemDefault(&box);
            }
        }
        if (fn_8020F6F8() > 0) {
            {
                TextBox *opt = COURSE_LAYOUT->FindText("random_item");
                if (opt != 0) {
                    long selected = 0;
                    long style;
                    TextBox box;
                    if (gTrackMusicSelection == -1 && gTrackMusicRandomAll == 0) {
                        selected = 1;
                    }
                    style = selected ? 3 : 6;
                    DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", style, COURSE_LAYOUT->FindPane("random_box"));
                    box = *opt;
                    if (selected) {
                        box.color = hilite;
                    }
                    DrawTextElemDefault(&box);
                }
            }
            {
                TextBox *opt = COURSE_LAYOUT->FindText("random_all_item");
                if (opt != 0) {
                    long selected = 0;
                    long style;
                    TextBox box;
                    if (gTrackMusicSelection == -1 && gTrackMusicRandomAll == 1) {
                        selected = 1;
                    }
                    style = selected ? 3 : 6;
                    DrawThreePartBar(COURSE_LAYOUT, (long)"sdbar_art", style, COURSE_LAYOUT->FindPane("random_all_box"));
                    box = *opt;
                    if (selected) {
                        box.color = hilite;
                    }
                    DrawTextElemDefault(&box);
                }
            }
        }
        DrawTextElemDefault(COURSE_LAYOUT->FindText("select_song_prompt"));
        DrawLayoutTextF(COURSE_LAYOUT, "page_count", "%d / %d", gTrackMusicPage + 1, gTrackMusicPageCount);
        DrawTextElemDefault(COURSE_LAYOUT->FindText("page_label"));
        if (gTrackMusicPage < gTrackMusicPageCount - 1 && gTrackMusicSelection >= 0) {
            DrawLayoutArtByName(COURSE_LAYOUT, "next_arrow", "right_arrow_art", 1);
        }
        if (gTrackMusicPage > 0 && gTrackMusicSelection >= 0) {
            DrawLayoutArtByName(COURSE_LAYOUT, "prev_arrow", "left_arrow_art", 1);
        }
        DrawTextElemDefault(COURSE_LAYOUT->FindText("cancel_prompt"));
    }
    FlushDashDrawing();
    ResetTevAlpha();
}
extern "C" {

extern void ChangeTrackMusicPage(long);
extern void SaveTrackMusicChoice(void);
extern long PlayNextSound(void);
long HandleTrackMusicKey(long arg0) {
    switch (arg0) {
    case 0x126:
        ChangeTrackMusicSelection(-1);
        break;
    case 0x128:
        ChangeTrackMusicSelection(1);
        break;
    case 0x127:
        ChangeTrackMusicPage(1);
        break;
    case 0x125:
        ChangeTrackMusicPage(-1);
        break;
    case 0x53: {
        long (*hook)(long) = (long (*)(long))gTrackMusicKeyCallback;
        hook(arg0 == 0x58);
        SaveTrackMusicChoice();
        break;
    }
    case 0x113:
    case 0x1B:
        break;
    default:
        return 0;
    }
    PlayNextSound();
    return 1;
}

extern long fn_80265D64(void);
extern void PausePhysics(void);
extern void SetPrimaryOnlyFlag(void);
extern void SetVolumeClamped(long, float);
extern long GetPhysicsRaceOpts(void);
extern void *GetEvent__Fi(long);
extern unsigned char gTrackMusicDefaultAll;
extern unsigned char gTrackMusicRandomAll;
}  // extern "C"
extern "C" void UpdateTrackMusicMenu(void) {
    long mode;
    long count;
    EventInfo *object;

    if (gTrackMusicSongCountChanged) {
        gTrackMusicSelection = -2;
        if (gTrackMusicSongCount > 0) {
            SelectEventTrackMusic();
            object = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
            mode = *(long *)FindTrackMusicEntry(object->GetString("name", "invalid_contest"));
            if (mode == 1) {
                gTrackMusicSelection = -1;
            } else if (mode == 2) {
                if (gTrackMusicIndex >= 0) {
                    gTrackMusicPage = gTrackMusicIndex / 10;
                    gTrackMusicSelection = gTrackMusicIndex % 10;
                }
            }
        }
    }
    count = gTrackMusicSongCount / 10;
    gTrackMusicPageCount = count;
    if (gTrackMusicSongCount % 10 != 0 || gTrackMusicSongCount == 0) {
        count++;
        gTrackMusicPageCount = count;
    }
    if (gTrackMusicPage >= count) {
        gTrackMusicPage = 0;
    }
}
extern "C" {

}  // extern "C"
extern "C" void OpenTrackMusicMenu(void) {
    long mode;
    long n;
    long q;
    long r;
    EventInfo *object;

    if (fn_80265D64() == 0) {
        PausePhysics();
    }
    SetPrimaryOnlyFlag();
    SetVolumeClamped(gTrackMusicVolumeHandle, 0.0f);
    gTrackMusicSelection = -2;
    gTrackMusicPage = 0;
    gTrackMusicPrevIndex = gTrackMusicIndex;
    gTrackMusicDefaultAll = 0;
    gTrackMusicRandomAll = 0;
    object = *(EventInfo **)((long *)GetEvent__Fi(*(long *)GetPhysicsRaceOpts()) + 8);
    mode = *(long *)FindTrackMusicEntry(object->GetString("name", "invalid_contest"));
    if (mode == 1) {
        gTrackMusicSelection = -1;
    } else if (mode == 2) {
        n = gTrackMusicIndex;
        if (n >= 0) {
            q = n / 10;
            r = n % 10;
            gTrackMusicPage = q;
            gTrackMusicSelection = r;
        }
    }
}
extern "C" {

extern void ClearSoundPrimaryOnly(void);
extern void ResumePhysics(void);
void CloseTrackMusicMenu(void) {
    SetVolumeClamped(gTrackMusicVolumeHandle, 1.0f);
    ClearSoundPrimaryOnly();
    ResumePhysics();
}

extern void SafeSprintf(void *, ...);
extern unsigned char gRaceMusicLoaded;
extern unsigned char gPostRaceMusicLoaded;
extern unsigned char gPreRaceMusicLoaded;
// Code of main that had no source file yet: decomp.wtf gave it this one.
 // split_file divides it into the game's real files (file_status shows its range).

    extern long GetMp3TrackName(long);
extern void ShuffleTrackMusic(void);
extern long FindFreeTrackMusicEntry(void);
extern int stricmp(const char *, const char *);
extern int fn_8002B1D8(const char *, const char *, int);

// The module's statics: tag, list terminator, marker, then the two lists. fn_802114F4 is the __sinit of
// this unit and the two weak list dtors follow it (they sat at the head of uiapi's split).
}  // extern "C"
// ModuleTag comes from game/common.h (via game/ilayout.h).
char gTrackMusicSaveData[0x6400];
Unk_804900AC gTrackMusicSongs;
Unk_804902C4 gTrackMusicShuffle;
char gRaceSongName[0x40];
extern "C" {

// The unit's .sbss (0x8055EEBC-0x8055EEF7).
long gTrackMusicSongCount;
unsigned char gTrackMusicSongCountChanged;
long gTrackMusicShuffleIndex;
unsigned char gTrackMusicRequestSuppressionEnabled;
long gTrackMusicRequestWindowStartTime;
long gTrackMusicGoalLineSound;
long gTrackMusicLayout;
void * gTrackMusicKeyCallback;
void * gTrackMusicDrawCallback;
long gTrackMusicSelection;
long gTrackMusicPage;
long gTrackMusicPageCount;
unsigned char gTrackMusicDefaultAll;
unsigned char gTrackMusicRandomAll;
long gTrackMusicVolumeHandle;
unsigned char gRaceMusicLoaded;
unsigned char gPostRaceMusicLoaded;
unsigned char gPreRaceMusicLoaded;
}  // extern "C"
