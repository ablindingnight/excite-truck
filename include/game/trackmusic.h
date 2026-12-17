// Track music selection, playback state, and volume.
#ifndef GAME_TRACKMUSIC_H
#define GAME_TRACKMUSIC_H

#include "types.h"

// Saved entry modes; the scan sentinel is never stored as a choice.
enum TrackMusicEntryMode {
    kTrackMusicOff = 0,
    kTrackMusicShuffle = 1,
    kTrackMusicFixedSong = 2,
    kTrackMusicScanUnset = 3,
};

// The options selector; per-event covers fixed or mixed choices.
enum TrackMusicSelectionMode {
    kTrackMusicAllOff = 0,
    kTrackMusicAllShuffle = 1,
    kTrackMusicPerEvent = 2,
};

enum TrackMusicLimits {
    kTrackMusicEntriesPerIdentity = 64,
};

class RaceSetup;

extern "C" {
void RegisterTrackMusicSaveData(void);
void InitTrackMusic(void);
void MarkRaceMusicReady(RaceSetup* setup);
void ShutdownTrackMusic(void);
void ResetTrackMusic(void);
long HasTrackMusic(void);
long HasMp3Tracks(void);
long HasNoTrackMusic(void);
void SetTrackMusicVolume(float volume);
void SetTrackMusicMode(long mode);
long GetTrackMusicMode(void);
void UpdateTrackMusic(unsigned char muted);
void InitTrackMusicDash(void);
void FreeTrackMusicDash(void);
void SetTrackMusicCallbacks(int(*key_callback)(int), void(*draw_callback)(void));
void DrawTrackMusicMenu(void);
int HandleTrackMusicKey(int key);
void UpdateTrackMusicMenu(void);
void OpenTrackMusicMenu(void);
void CloseTrackMusicMenu(void);
}

#endif
