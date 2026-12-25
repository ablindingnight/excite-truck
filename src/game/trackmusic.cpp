// Saved event music / SD MP3 picker menu: maps per-identity event selections to tracks or SD MP3 files.
// Talks to: sdmp3, trackmusic, musicplr, mcsys, ident, menu; called by options/event menus.
// Adapted from upstream (github.com/orangedude27/excite-truck, CC0).
#include "game/sdmp3.h"
#include "game/trackmusic.h"
#include "game/amaster.h"
#include "game/musicplr.h"
#include <string.h>
#include "game/common.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/artelem.h"
#include "game/ovlayout.h"
#include "game/textelem.h"
#include "game/layoutart.h"
#include "game/strfunc.h"
#include "game/mrender.h"
#include "game/uidraw.h"
#include "game/res.h"
#include "game/mcsys.h"
#include "game/physics.h"
#include "game/ident.h"
#include "game/identevent.h"
#include "game/random.h"
#include "game/swap.h"
#include "game/stub16.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/gamedb.h"
#include "game/raceopts.h"
  
#include "game/gart.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/strcopy.h"
#include "game/keycode.h"
#include "game/simplearray.h"
#include "game/dashhelper.h"
#include "game/v2ops.h"
#include "game/ilayout.h"
#include "game/replay.h"
#include "game/loading.h"
// One saved event selection: 64 entries per identity, four identities.
// SetTrackMusicEntry writes both strings; mode 0 is off and 1 is shuffled.
struct TrackMusicEntry {
    long mode;
    char contest_name[0x20];
    char song_name[0x40];
};

extern FixedSimpleArray<const char*, 128> gTrackMusicSongs;
extern unsigned char gRaceMusicLoaded;
extern unsigned char gPostRaceMusicLoaded;
extern unsigned char gPreRaceMusicLoaded;
extern TrackMusicEntry gTrackMusicSaveData[kIdentitySlotCount * kTrackMusicEntriesPerIdentity];
extern void SetAllTrackMusic(long mode, long identity);
extern FixedSimpleArray<long, 128> gTrackMusicShuffle;
extern long gTrackMusicShuffleIndex;
extern GameSound *gTrackMusicGoalLineSound;
extern ILayout *gTrackMusicLayout;
/* The two menu songs, the current and the saved song (-1 = none)
   and the music-on flag. */
const char *gPostRaceMusicName = "mus_postrace";
const char *gPreRaceMusicName = "mus_prerace";
long gTrackMusicIndex = -1;
long gTrackMusicPrevIndex = -1;
unsigned char gTrackMusicMuted = 1;

long GetTrackMusicPresetIndex(long slot) { return -1; }
 
// Builds a song's stream file name ("<name>.mp3") in buf.
char* FormatMp3FileName(const char* stem, char* dest, long capacity) {
    SafeSprintf(dest, capacity, "%s.mp3", stem);
    return dest;
}
 
// Builds a song's description file name ("<name>.sng") in buf.
char* FormatSongFileName(const char* stem, char* dest, long capacity) {
    SafeSprintf(dest, capacity, "%s.sng", stem);
    return dest;
}

extern char gRaceSongName[0x40];

// For the race song (gRaceSongName), "mus_postrace" and "mus_prerace" not loaded yet whose "<name>.sng" set is loaded:
// waits for that set, loads "<name>.mp3" into MP3 slot 0, 1 or 2, logs "Tried to load %s!" and marks it loaded.
void LoadTrackMusicFiles(void) {
    char buf[0x40];
    if (!gRaceMusicLoaded && IsResourceSetLoaded(FormatSongFileName(gRaceSongName, buf, sizeof(buf)))) {
        WaitForResourceSet(FormatSongFileName(gRaceSongName, buf, sizeof(buf)));
        LoadMp3Resource(0, FormatMp3FileName(gRaceSongName, buf, sizeof(buf)));
        DebugPrint("Tried to load %s!", buf);
        gRaceMusicLoaded = 1;
    }
    if (!gPostRaceMusicLoaded && IsResourceSetLoaded(FormatSongFileName(gPostRaceMusicName, buf, sizeof(buf)))) {
        WaitForResourceSet(FormatSongFileName(gPostRaceMusicName, buf, sizeof(buf)));
        LoadMp3Resource(1, FormatMp3FileName(gPostRaceMusicName, buf, sizeof(buf)));
        DebugPrint("Tried to load %s!", buf);
        gPostRaceMusicLoaded = 1;
    }
    if (!gPreRaceMusicLoaded && IsResourceSetLoaded(FormatSongFileName(gPreRaceMusicName, buf, sizeof(buf)))) {
        WaitForResourceSet(FormatSongFileName(gPreRaceMusicName, buf, sizeof(buf)));
        LoadMp3Resource(2, FormatMp3FileName(gPreRaceMusicName, buf, sizeof(buf)));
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
 
TrackMusicEntry* GetTrackMusicEntries(long identity) {
    long offset = identity * kTrackMusicEntriesPerIdentity;
    return gTrackMusicSaveData + offset;
}

// Zeroes the identity's 64 saved entries, then sets the mode of each to mode.
void SetAllTrackMusic(long mode, long identity) {
    long i;
    TrackMusicEntry* ptr;

    ptr = GetTrackMusicEntries(identity);
    memset(ptr, 0, sizeof(TrackMusicEntry) * kTrackMusicEntriesPerIdentity);
    for (i = 0; i < kTrackMusicEntriesPerIdentity; i++) {
        ptr[i].mode = mode;
    }
}
 
void track_music_identity_changed(int identity, int event) {
    if (event != kIdentCleared) {
        return;
    }
    SetAllTrackMusic(kTrackMusicOff, identity);
}
 
long CountMp3Tracks(void) {
    return GetMp3TrackCount();
}
 
long NextRandomSong(void) {
    long value = gTrackMusicShuffle[gTrackMusicShuffleIndex];
    gTrackMusicShuffleIndex = (gTrackMusicShuffleIndex + 1) % gTrackMusicShuffle.count;
    return value;
}


// Fills gTrackMusicShuffle with 0 to count-1 for the songs in gTrackMusicSongs, shuffles it by swapping each slot with
// a random one, then sets gTrackMusicShuffleIndex to 0. With no songs it leaves the list empty and returns.
void ShuffleTrackMusic(void) {
    long count = gTrackMusicSongs.count;
    long i;
    gTrackMusicShuffle.Clear();
    if (count == 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        gTrackMusicShuffle.Push(i);
    }
    for (i = 0; i < gTrackMusicShuffle.count; i++) {
        long index = RandomInt(6, gTrackMusicShuffle.count);
        Swap(gTrackMusicShuffle[i], gTrackMusicShuffle[index]);
    }
    gTrackMusicShuffleIndex = 0;
}

// Refills gTrackMusicSongs with the names of the MP3 tracks (as many as it can hold), then calls ShuffleTrackMusic.
void LoadTrackMusicSongs(void) {
    long cap = gTrackMusicSongs.cap;
    long n;
    long i;
    gTrackMusicSongs.Clear();
    n = GetMp3TrackCount();
    if (cap < n) {
        n = cap;
    }
    for (i = 0; i < n; i++) {
        gTrackMusicSongs.Push(GetMp3TrackName(i));
    }
    ShuffleTrackMusic();
}
// Returns the index of the first entry of the current identity whose contest_name is empty, or 0 when none is.
long FindFreeTrackMusicEntry(void) {
    TrackMusicEntry* e = GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    for (i = 0; i < kTrackMusicEntriesPerIdentity; e++, i++) {
        if (e->contest_name[0] == 0) {
            return i;
        }
    }
    return 0;
}

// Returns the current identity's entry whose contest_name equals name (ignoring case), else its first entry with an
// empty contest_name (the first entry when none is empty).
TrackMusicEntry* FindTrackMusicEntry(const char *name) {
    TrackMusicEntry* e;
    TrackMusicEntry* base = GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    e = base;
    for (i = 0; i < kTrackMusicEntriesPerIdentity; e++, i++) {
        if (strcasecmp(e->contest_name, name) == 0) {
            return base + i;
        }
    }
    return base + FindFreeTrackMusicEntry();
}

long FindSongIndex(const char *name) {
    long i;
    for (i = 0; i < gTrackMusicSongs.count; i++) {
        if (strncasecmp(gTrackMusicSongs[i], name, 0x3F) == 0) {
            return i;
        }
    }
    return GetTrackMusicPresetIndex(0);
}

const char *GetContestSongName(const char *name) {
    TrackMusicEntry* p = FindTrackMusicEntry(name);
    if (p != 0) {
        if (p->mode == kTrackMusicOff) {
            return 0;
        }
        if (p->mode == kTrackMusicShuffle) {
            return gTrackMusicSongs[NextRandomSong()];
        }
        return p->song_name;
    }
    return 0;
}

// Returns the index in gTrackMusicSongs of the song set for the contest name (a random one when it is shuffled), or
// GetTrackMusicPresetIndex(0) when there are no songs, the contest is off or the song is not in the list.
long GetContestSongIndex(const char *name) {
    const char *found;
    if (gTrackMusicSongs.count == 0) {
        return GetTrackMusicPresetIndex(0);
    } else if ((found = GetContestSongName(name)) != 0) {
        return FindSongIndex(found);
    } else {
        return GetTrackMusicPresetIndex(0);
    }
}

extern long gTrackMusicSongCount;
extern long gTrackMusicSelection;
extern long gTrackMusicPage;
extern long gTrackMusicPageCount;
// Sets gTrackMusicIndex to GetContestSongIndex for the current event's "name" ("invalid_contest" if absent), keeping a
// current preset 1 or 2 over a preset 0 result; requests an MP3 abort first when that changes a set index (not -1).
void SelectEventTrackMusic(void) {
    ValueNode *object = GetEvent(GetPhysicsRaceOpts()->event)->node;
    const char *name = object->GetString("name", "invalid_contest");
    long idx = GetContestSongIndex(name);
    if (idx >= 0 && idx < gTrackMusicSongs.count) {
        DebugPrint("TrackMusic: Found song %d (%s) for event %s", idx, gTrackMusicSongs[idx], name);
    }
    if (idx == GetTrackMusicPresetIndex(0) && gTrackMusicIndex == GetTrackMusicPresetIndex(1)) {
        idx = GetTrackMusicPresetIndex(1);
    }
    if (idx == GetTrackMusicPresetIndex(0) && gTrackMusicIndex == GetTrackMusicPresetIndex(2)) {
        idx = GetTrackMusicPresetIndex(2);
    }
    if (gTrackMusicIndex != -1 && gTrackMusicIndex != idx) {
        RequestMp3Abort();
    }
    gTrackMusicIndex = idx;
}
void SetTrackMusicEntry(long mode, const char *label, const char *name) {
    TrackMusicEntry* e = FindTrackMusicEntry(name);
    memset(e, 0, 4);
    e->mode = mode;
    strncpy(e->song_name, label, 0x3F);
    SafeStrCopy(e->contest_name, name, 0x20);
}

// Clears the MP3 track request and requests an abort, then sets gTrackMusicIndex from gTrackMusicSelection: -2 gives
// preset 0, -1 the next random song, otherwise the selected row plus 10 times gTrackMusicPage.
void ApplyTrackMusicSelection(void) {
    ClearMp3TrackRequest();
    RequestMp3Abort();
    if (gTrackMusicSelection == -2) {
        gTrackMusicIndex = GetTrackMusicPresetIndex(0);
    } else if (gTrackMusicSelection == -1) {
        gTrackMusicIndex = NextRandomSong();
    } else {
        gTrackMusicIndex = gTrackMusicSelection + gTrackMusicPage * 10;
    }
}
// Left/right in the track music menu (dir -1 or 1). At -2 (default, with songs) only right acts, moving to -1 (random);
// at -1 only left acts, back to -2. Otherwise steps gTrackMusicPage within the page count and, if it changed, pulls a
// row past the last song back to it (-2 with no songs) and applies the selection when it is a song row.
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
    long old = gTrackMusicPage;
    page = MinI(MaxI(old + dir, 0), gTrackMusicPageCount - 1);
    gTrackMusicPage = page;
    count = gTrackMusicSongCount;
    if (old == page) {
        return;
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

// Moves gTrackMusicSelection by step (up -1, down 1), or sets it to -2 with no songs. From -2 or -1 only step 1 acts
// (to row 0); otherwise below row 0 gives -2 and it stops at the page's last row. Applies the selection if it changed.
void ChangeTrackMusicSelection(long step) {
    long old = gTrackMusicSelection;
    long value = gTrackMusicSongCount;
    long digit;
    if (value == 0) gTrackMusicSelection = -2;
    else {
        digit = 9;
        if ((gTrackMusicPage + 1) * 10 >= value) digit = (value - 1) % 10;
        if (old == -2) { if (step == 1) gTrackMusicSelection = 0; }
        else if (old == -1) { if (step == 1) gTrackMusicSelection = 0; }
        else {
            gTrackMusicSelection += step;
            if (gTrackMusicSelection < 0) gTrackMusicSelection = -2;
            if (gTrackMusicSelection > digit) gTrackMusicSelection = digit;
        }
    }
    if (old != gTrackMusicSelection) ApplyTrackMusicSelection();
}

extern unsigned char gTrackMusicDefaultAll;
extern unsigned char gTrackMusicRandomAll;
// Clears the MP3 request and saves the menu's choice for the current event ("name", or "invalid_contest"): -2 saves
// kTrackMusicOff and -1 kTrackMusicShuffle, for all of the identity's entries when gTrackMusicDefaultAll or
// gTrackMusicRandomAll is set; a song saves kTrackMusicFixedSong with its name and becomes gTrackMusicIndex.
void SaveTrackMusicChoice(void) {
    ValueNode *ev;
    ClearMp3TrackRequest();
    if (gTrackMusicSelection == -2) {
        ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
        SetTrackMusicEntry(kTrackMusicOff, "", ev->GetString("name", "invalid_contest"));
        if (gTrackMusicDefaultAll) {
            SetAllTrackMusic(kTrackMusicOff, IdentGetCurrentSlot());
        }
    } else if (gTrackMusicSelection == -1) {
        ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
        SetTrackMusicEntry(kTrackMusicShuffle, "", ev->GetString("name", "invalid_contest"));
        if (gTrackMusicRandomAll) {
            SetAllTrackMusic(kTrackMusicShuffle, IdentGetCurrentSlot());
        }
    } else {
        long idx = gTrackMusicSelection + gTrackMusicPage * 10;
        ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
        SetTrackMusicEntry(kTrackMusicFixedSong, gTrackMusicSongs.data[idx], ev->GetString("name", "invalid_contest"));
        gTrackMusicIndex = idx;
    }
}
// Draws pictures first_picture to first_picture + 2 of art set art_name left to right across box src: the two ends at
// their own widths, the middle one stretched over the rest of src->w. Does nothing without a panel or box.
void DrawThreePartBar(ILayout *panel, const char *art_name, long first_picture, const GartElem *src) {
    GartElem b;
    gArtSet* art;
    long i;

    if (panel == 0 || src == 0) return;
    art = panel->FindSet(art_name);
    b = *src;
    for (i = 0; i < 3; i++) {
        long idx = first_picture + i;
        if (i == 1) {
            float right = GetPictureWidth(art, first_picture + 2);
            b.w = (src->w - GetPictureWidth(art, first_picture)) - right;
        } else {
            b.w = GetPictureWidth(art, idx);
        }
        DrawLayoutArtPart(panel, &b, art_name, idx);
        b.pos.x += b.w;
    }
}
  // ident.cpp
void RegisterTrackMusicSaveData(void) {
    memset(&gTrackMusicSaveData, 0, sizeof(gTrackMusicSaveData));
    AddMemCardChunk('Tmus', 0, gTrackMusicSaveData, sizeof(gTrackMusicSaveData), 0);
    IdentRegisterCallback(&track_music_identity_changed);
}
 
void InitTrackMusic(void) {
    gTrackMusicGoalLineSound = CreateSound2D("goalline.sfx", kSndClassCountdown);
    RequestMp3Abort();
    ClearMp3TrackRequest();
    SelectEventTrackMusic();
}
 
void MarkRaceMusicReady(RaceSetup* setup) {
    MarkRaceMusicLoaded();
}

// Sets the MP3 volume to 0.0f, clears the track request, waits for the abort, deletes gTrackMusicLayout, sets
// gTrackMusicIndex to -1, clears the race music loaded flags and deletes the goal line sound. FreeRaceMusic calls it.
void ShutdownTrackMusic(void) {
    SetMp3Volume(0.0f);
    ClearMp3TrackRequest();
    WaitForMp3TrackAbort();
    delete gTrackMusicLayout;
    gTrackMusicLayout = 0;
    gTrackMusicIndex = -1;
    ClearRaceMusicLoaded();
    delete gTrackMusicGoalLineSound;
    gTrackMusicGoalLineSound = 0;
}
extern unsigned char gTrackMusicSongCountChanged;
extern unsigned char gTrackMusicRequestSuppressionEnabled;
extern long gTrackMusicRequestWindowStartTime;
// Sets gTrackMusicMuted to 1 and clears the song count changed and request suppression flags and the window start.
// Unless the replay screen is active or the arena done, a preset 1 gTrackMusicIndex returns to preset 0 with an abort.
void ResetTrackMusic(void) {
    gTrackMusicMuted = 1;
    gTrackMusicSongCountChanged = 0;
    gTrackMusicRequestSuppressionEnabled = 0;
    gTrackMusicRequestWindowStartTime = 0;
    if (IsReplayScreenActive() == 0 && IsArenaDone() == 0 &&
        gTrackMusicIndex == GetTrackMusicPresetIndex(1)) {
        gTrackMusicIndex = GetTrackMusicPresetIndex(0);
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

// All off or all shuffle sets every event's track music to that for the current identity; per event leaves each
// event's own setting.
void SetTrackMusicMode(long mode) {
    switch (mode) {
    case kTrackMusicAllOff:
        SetAllTrackMusic(kTrackMusicOff, IdentGetCurrentSlot());
        break;
    case kTrackMusicAllShuffle:
        SetAllTrackMusic(kTrackMusicShuffle, IdentGetCurrentSlot());
        break;
    case kTrackMusicPerEvent:  // every event keeps its own setting
        break;
    }
}

// Returns the race music setting for the current identity: kTrackMusicAllOff or kTrackMusicAllShuffle when all 64 of
// its entries are off or all shuffle, kTrackMusicPerEvent when they differ or all hold a song.
long GetTrackMusicMode(void) {
    long mode = kTrackMusicScanUnset;
    TrackMusicEntry* e = GetTrackMusicEntries(IdentGetCurrentSlot());
    long i;
    for (i = 0; i < kTrackMusicEntriesPerIdentity; e++, i++) {
        if (mode == kTrackMusicScanUnset) {
            mode = e->mode;
        } else if (e->mode != mode) {
            return kTrackMusicPerEvent;
        }
    }
    switch (mode) {
    case kTrackMusicOff:
        return kTrackMusicAllOff;
    case kTrackMusicShuffle:
        return kTrackMusicAllShuffle;
    case kTrackMusicFixedSong:
        return kTrackMusicPerEvent;
    }
    return kTrackMusicAllOff;
}
 
extern VolumeHandle* gTrackMusicVolumeHandle;
extern long gTrackMusicRequestWindowStartTime;
// Loads any pending race, pre-race and post-race songs and reloads the song list when the MP3 track count changes.
// With a song set, it requests gTrackMusicIndex when no track is requested (outside the 4 s window; a shuffled event
// moves on to a random song), and turns MP3 off or on when muted changes.
void UpdateTrackMusic(unsigned char muted) {
    long count;
    long loading;
    long busy;
    long now;
    long inWindow;
    ValueNode *object;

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

    loading = IsLoadingActive() && !IsReplayScreenActive();
    busy = 1;
    if (!IsArenaDone() && !IsReplayScreenActive()) {
        busy = 0;
    }

    if (gTrackMusicIndex == -1) {
        return;
    }
    if (gTrackMusicIndex == GetTrackMusicPresetIndex(0) && loading) {
        gTrackMusicIndex = GetTrackMusicPresetIndex(2);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    } else if (gTrackMusicIndex == GetTrackMusicPresetIndex(2) && !loading) {
        gTrackMusicIndex = GetTrackMusicPresetIndex(0);
        ClearMp3TrackRequest();
        RequestMp3Abort();
    } else if (gTrackMusicIndex == GetTrackMusicPresetIndex(0) && busy) {
        gTrackMusicIndex = GetTrackMusicPresetIndex(1);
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
        object = GetEvent(GetPhysicsRaceOpts()->event)->node;
        if (FindTrackMusicEntry(object->GetString("name", "invalid_contest"))->mode == kTrackMusicShuffle &&
            gTrackMusicSongCount > 0) {
            gTrackMusicIndex = NextRandomSong();
        }
    }

    if (gTrackMusicMuted != muted) {
        if (muted) {
            DisableMp3();
        } else {
            EnableMp3();
        }
    }
    gTrackMusicMuted = muted;
}
void InitTrackMusicDash(void) {
    gTrackMusicLayout = LoadOverlayLayout("tmuslyt.val");
    gTrackMusicVolumeHandle = AllocateVolumeHandle("TrkMusDash");
}
void FreeTrackMusicDash(void) {
    FreeVolumeHandle(&gTrackMusicVolumeHandle);
    // The game calls the layout's deleting destructor. Written as a delete through the real type: an explicit call of
    // the first slot on a view class only destroyed it on the PC (Itanium splits complete/deleting dtors).
    delete gTrackMusicLayout;
    gTrackMusicLayout = 0;
}
extern int (*gTrackMusicKeyCallback)(int);
extern void (*gTrackMusicDrawCallback)(void);
void SetTrackMusicCallbacks(int (*key_callback)(int), void (*draw_callback)(void)) {
    gTrackMusicKeyCallback = key_callback;
    gTrackMusicDrawCallback = draw_callback;
}

// Draws the custom-course menu: a page of 10 names with their numbers, the cursor, the option buttons,
// the page counter and the page arrows.
void DrawTrackMusicMenu(void) {
    ValMatrix camera;

    if (gTrackMusicDrawCallback != 0) {
        gTrackMusicDrawCallback();
    }
    ResetTransformMatrix(&camera);
    SetRenderCamera(&camera);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
    DrawDashSolidRect(0x7F000000, (-428.0f), 241.0f, 855.0f, 482.0f);
    FlushDashDrawing();
    if (gTrackMusicLayout != 0) {
        V2 col;
        V2 step;
        V2 cursor;
        long hilite;
        TextElem *name;
        TextElem *num;
        TextElem *next;
        GartElem *mark;
        long base;
        long i;

        DrawThreePartBar(gTrackMusicLayout, "sdbar_art", 0, gTrackMusicLayout->FindBox("main_box"));
        hilite = AlphaRGB(GetUIPulse(1), 0xFFFF00);
        col.x = 0.0f;
        col.y = 0.0f;
        step.x = 0.0f;
        step.y = 0.0f;
        cursor.x = 0.0f;
        cursor.y = 0.0f;
        // Measure row spacing and cursor offset from the layout, then draw up to ten songs on this page.
        name = gTrackMusicLayout->Find("item0");
        num = gTrackMusicLayout->Find("num0");
        next = gTrackMusicLayout->Find("item1");
        if (name != 0 && num != 0 && next != 0) {
            col.x = num->pos.x - name->pos.x;
            col.y = num->pos.y - name->pos.y;
            step.x = next->pos.x - name->pos.x;
            step.y = next->pos.y - name->pos.y;
        }
        mark = gTrackMusicLayout->FindBox("item0_box");
        if (mark != 0 && name != 0) {
            CalculateVectorDifference(&cursor, &mark->pos, &name->pos);
        }
        base = gTrackMusicPage * 10;
        for (i = base; i < gTrackMusicSongs.count && i < base + 10; i++) {
            long row = i - base;
            TextElem nameBox;
            TextElem numBox;
            char buf[0xFF];
            nameBox = *name;
            nameBox.pos.x = nameBox.pos.x + step.x * row;
            nameBox.pos.y = nameBox.pos.y + step.y * row;
            numBox = *num;
            numBox.pos.x = nameBox.pos.x + col.x;
            numBox.pos.y = nameBox.pos.y + col.y;
            if (row == gTrackMusicSelection) {
                GartElem *cur = gTrackMusicLayout->FindBox("item0_box");
                if (cur != 0) {
                    GartElem b;
                    b = *cur;
                    b.pos.x = nameBox.pos.x + cursor.x;
                    b.pos.y = nameBox.pos.y + cursor.y;
                    DrawThreePartBar(gTrackMusicLayout, "sdbar_art", 9, &b);
                }
                nameBox.color = hilite;
                numBox.color = hilite;
            }
            memset(buf, 0, sizeof(buf));
            strncpy(buf, gTrackMusicSongs[i], sizeof(buf) - 1);
            while (strlen(buf) > 4 && CalculateDashTextWidth(buf, nameBox.scale) > 385.0f) {
                buf[strlen(buf) - 1] = 0;
            }
            DrawTextElementf(&nameBox, "%s", buf);
            DrawTextElementf(&numBox, "%d.", i + 1);
        }
        // Draw the Default / Default All and (when MP3s exist) Random / Random All option buttons.
        TextElem *opt = gTrackMusicLayout->Find("default_item");
        if (opt != 0) {
            long selected = 0;
            long style;
            TextElem box;
            selected = gTrackMusicSelection == -2 && gTrackMusicDefaultAll == 0;
            style = selected ? 3 : 6;
            DrawThreePartBar(gTrackMusicLayout, "sdbar_art", style, gTrackMusicLayout->FindBox("default_box"));
            box = *opt;
            if (selected) {
                box.color = hilite;
            }
            DrawTextElemDefault(&box);
        }
        opt = gTrackMusicLayout->Find("default_all_item");
        if (opt != 0) {
            long selected = 0;
            long style;
            TextElem box;
            if (gTrackMusicSelection == -2 && gTrackMusicDefaultAll == 1) {
                selected = 1;
            }
            style = selected ? 3 : 6;
            DrawThreePartBar(gTrackMusicLayout, "sdbar_art", style, gTrackMusicLayout->FindBox("default_all_box"));
            box = *opt;
            if (selected) {
                box.color = hilite;
            }
            DrawTextElemDefault(&box);
        }
        if (CountMp3Tracks() > 0) {
            TextElem *opt = gTrackMusicLayout->Find("random_item");
            if (opt != 0) {
                long selected = 0;
                long style;
                TextElem box;
                if (gTrackMusicSelection == -1 && gTrackMusicRandomAll == 0) {
                    selected = 1;
                }
                style = selected ? 3 : 6;
                DrawThreePartBar(gTrackMusicLayout, "sdbar_art", style, gTrackMusicLayout->FindBox("random_box"));
                box = *opt;
                if (selected) {
                    box.color = hilite;
                }
                DrawTextElemDefault(&box);
            }
            opt = gTrackMusicLayout->Find("random_all_item");
            if (opt != 0) {
                long selected = 0;
                long style;
                TextElem box;
                if (gTrackMusicSelection == -1 && gTrackMusicRandomAll == 1) {
                    selected = 1;
                }
                style = selected ? 3 : 6;
                DrawThreePartBar(gTrackMusicLayout, "sdbar_art", style,
                                 gTrackMusicLayout->FindBox("random_all_box"));
                box = *opt;
                if (selected) {
                    box.color = hilite;
                }
                DrawTextElemDefault(&box);
            }
        }
        // Draw the footer prompts, page counter, and left/right page arrows.
        DrawTextElemDefault(gTrackMusicLayout->Find("select_song_prompt"));
        DrawLayoutTextF(gTrackMusicLayout, "page_count", "%d / %d", gTrackMusicPage + 1, gTrackMusicPageCount);
        DrawTextElemDefault(gTrackMusicLayout->Find("page_label"));
        if (gTrackMusicPage < gTrackMusicPageCount - 1 && gTrackMusicSelection >= 0) {
            DrawLayoutArtByName(gTrackMusicLayout, "next_arrow", "right_arrow_art", 1);
        }
        if (gTrackMusicPage > 0 && gTrackMusicSelection >= 0) {
            DrawLayoutArtByName(gTrackMusicLayout, "prev_arrow", "left_arrow_art", 1);
        }
        DrawTextElemDefault(gTrackMusicLayout->Find("cancel_prompt"));
    }
    FlushDashDrawing();
    ResetTevAlpha();
}
extern void ChangeTrackMusicPage(long dir);
extern void SaveTrackMusicChoice(void);
// Key handler of the track music mode: up/down move the selection, right/left the page, key 0x53 calls
// gTrackMusicKeyCallback with 0 and saves the choice, and pause and escape do nothing more. Those keys play
// PlayNextSound and return 1; any other key returns 0.
int HandleTrackMusicKey(int key) {
    switch (key) {
    case kKeyUp:
        ChangeTrackMusicSelection(-1);
        break;
    case kKeyDown:
        ChangeTrackMusicSelection(1);
        break;
    case kKeyRight:
        ChangeTrackMusicPage(1);
        break;
    case kKeyLeft:
        ChangeTrackMusicPage(-1);
        break;
    case 0x53: {
        int (*hook)(int) = gTrackMusicKeyCallback;
        hook(key == 0x58);
        SaveTrackMusicChoice();
        break;
    }
    case kKeyPause:
    case kKeyEscape:
        break;
    default:
        return 0;
    }
    PlayNextSound();
    return 1;
}

extern unsigned char gTrackMusicDefaultAll;
extern unsigned char gTrackMusicRandomAll;
// Update of the track music mode: when the MP3 song count changed, resets the selection to -2 and, with songs,
// reselects the event's music and moves to its saved choice (-1 for shuffle, gTrackMusicIndex's page and row for a
// song). Then sets gTrackMusicPageCount to the 10-song pages (at least 1) and moves a page past it back to 0.
void UpdateTrackMusicMenu(void) {
    long mode;
    long count;
    ValueNode *object;

    if (gTrackMusicSongCountChanged) {
        gTrackMusicSelection = -2;
        if (gTrackMusicSongCount > 0) {
            SelectEventTrackMusic();
            object = GetEvent(GetPhysicsRaceOpts()->event)->node;
            mode = FindTrackMusicEntry(object->GetString("name", "invalid_contest"))->mode;
            if (mode == kTrackMusicShuffle) {
                gTrackMusicSelection = -1;
            } else if (mode == kTrackMusicFixedSong) {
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
// Enter of the track music mode: pauses physics (outside a network session), sets the primary-only sound flag and the
// volume of gTrackMusicVolumeHandle to 0, saves gTrackMusicIndex in gTrackMusicPrevIndex, clears the two all flags and
// starts on the event's saved choice: -1 for shuffle, gTrackMusicIndex's page and row for a song, else -2 on page 0.
void OpenTrackMusicMenu(void) {
    long mode;
    ValueNode *object;

    if (IsNetworkSessionActive() == 0) {
        PausePhysics();
    }
    SetPrimaryOnlyFlag();
    SetVolumeClamped(gTrackMusicVolumeHandle, 0.0f);
    gTrackMusicSelection = -2;
    gTrackMusicPage = 0;
    gTrackMusicPrevIndex = gTrackMusicIndex;
    gTrackMusicDefaultAll = 0;
    gTrackMusicRandomAll = 0;
    object = GetEvent(GetPhysicsRaceOpts()->event)->node;
    mode = FindTrackMusicEntry(object->GetString("name", "invalid_contest"))->mode;
    if (mode == kTrackMusicShuffle) {
        gTrackMusicSelection = -1;
    } else if (mode == kTrackMusicFixedSong) {
        if (gTrackMusicIndex >= 0) {
            gTrackMusicPage = gTrackMusicIndex / 10;
            gTrackMusicSelection = gTrackMusicIndex % 10;
        }
    }
}
void CloseTrackMusicMenu(void) {
    SetVolumeClamped(gTrackMusicVolumeHandle, 1.0f);
    ClearSoundPrimaryOnly();
    ResumePhysics();
}

extern unsigned char gRaceMusicLoaded;
extern unsigned char gPostRaceMusicLoaded;
extern unsigned char gPreRaceMusicLoaded;
// Track-music playlist helpers shared by the race and music-select menus.

extern void ShuffleTrackMusic(void);
extern long FindFreeTrackMusicEntry(void);

// The module's statics: tag, list terminator, marker, then the two lists.
// ModuleTag comes from game/common.h (via game/ilayout.h).
TrackMusicEntry gTrackMusicSaveData[kIdentitySlotCount * kTrackMusicEntriesPerIdentity];
FixedSimpleArray<const char*, 128> gTrackMusicSongs;
FixedSimpleArray<long, 128> gTrackMusicShuffle;
char gRaceSongName[0x40];
long gTrackMusicSongCount;
unsigned char gTrackMusicSongCountChanged;
long gTrackMusicShuffleIndex;
unsigned char gTrackMusicRequestSuppressionEnabled;
long gTrackMusicRequestWindowStartTime;
GameSound *gTrackMusicGoalLineSound;
ILayout *gTrackMusicLayout;
int (*gTrackMusicKeyCallback)(int);
void (*gTrackMusicDrawCallback)(void);
long gTrackMusicSelection;
long gTrackMusicPage;
long gTrackMusicPageCount;
unsigned char gTrackMusicDefaultAll;
unsigned char gTrackMusicRandomAll;
VolumeHandle* gTrackMusicVolumeHandle;
unsigned char gRaceMusicLoaded;
unsigned char gPostRaceMusicLoaded;
unsigned char gPreRaceMusicLoaded;
