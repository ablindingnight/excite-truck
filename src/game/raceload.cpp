// Race resource loading (0x80009DC8-0x8000AC98): fills the racer slots from the chosen drivers and
// vehicles (plus "Trailer" slots), builds the track/resource/weather .trk names for the event and
// loads/unloads the track, car and overlay resources. Names are guesses.
// PreloadRace is the entry point; it also queues the sound resources, then waits for and unloads them.
// Talks to: gamedo (caller), res, driver, spubank, menumus, loadtimer, heightfld.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/strcopy.h"
#include "game/cartypes.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);
int LeagueGetPlayerCount(void);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void QueueResourceSet(const char* name);
void ReleaseResourceSet(const char* name);
void WaitForResourceSet(const char* name);
void fn_801DCDA0(void);
void FreeTrackHeightfield(void);
void fn_802E3D00(void);
void LoadSoundSamples(const char* name);
void* SpuQueueLoadBank(const char* name);
void UnloadAudioBankQueue(void* p);
void ReleaseSoundSamples(void);
void RoadSoundRaceLoad(void);
void LoadTrackMusic(RaceSetup* rs);
void MarkRaceMusicReady(RaceSetup* rs);
}
VehicleInfo* FindVehicleByFlags(u32 flags, int n);
int IsPlayerDriver(long id, int player);
void LoadTimerBegin(const char* name, int a, int b, f32 total);
void LoadTimerProgress(void);


static char gTrackFileName[64];  // track
char gRaceTrackResource[64];         // track resource
static char gTrackWeatherFileName[64];  // track weather
void* gRaceSpeechBank;            // race sounds
u8 gHasTrackResource;               // resource track used
u8 gHasTrackWeather;               // weather track used
EventInfo* gRaceEventInfo;

void FillCarDefs(RaceSetup* rs) {
    CarDef* s;
    CarDef tmp;
    int i;
    RaceCars* list = &rs->cars;
    int n = list->count;

    for (i = 0, s = list->defs; i < n; s++, i++) {
        DriverInfo* d = FindDriver(s->driver);
        VehicleInfo* v = FindVehicle(s->vehicle);
        s->flags = 0;
        s->unk74 = v->groups;
        s->unk64.v = 0.0f;
        SafeStrCopy(s->vehicleName, v->chassis, sizeof(s->vehicleName));
        s->type = kCarComputer;
        for (int p = 0; p < LeagueGetPlayerCount(); p++) {
            if (IsPlayerDriver(s->driver, p)) {
                s->type = kCarPlayer;
                s->flags = (s->flags & ~3) | (p & 3);
            }
        }
        SafeStrCopy(s->driverName, d->name, sizeof(s->driverName));
    }
    if (rs->opts.type & 0x1000) {
        for (i = list->count / 2; i < list->count; i++) {
            list->defs[i].type = kCarTrailer;
        }
    }
    if (rs->opts.type & 0x400) {
        tmp.type = kCarTrailer;
        SafeStrCopy(tmp.driverName, "Trailer", 64);
        SafeStrCopy(tmp.vehicleName, "", 32);
        tmp.driver = -31;
        tmp.vehicle = -31;
        tmp.flags = 0;
        tmp.unk74 = 0;
        for (int i = 0; i < n; i++) {
            CarDef* trailer = &list->defs[list->count++];
            s32 vehicle = FindVehicleByFlags(1, i)->id;
            *trailer = tmp;
            trailer->vehicle = vehicle;
            SafeStrCopy(trailer->vehicleName, FindVehicle(vehicle)->chassis, 32);
        }
    }
}

void FillCarsFromDavMap(RaceSetup* rs, DAVMap* __restrict map) {
    CarDef* s;
    RaceCars* list = &rs->cars;
    s = list->defs;

    rs->cars.count = map->num_vehicles;
    for (int i = 0; i < list->count; i++, s++) {
        s->driver = map->drivers[i];
        s->vehicle = map->vehicles[i];
    }
    FillCarDefs(rs);
}

void ForCarResource(void (*fn)(const char* name), const char* car) {
    char name[32];
    SafeSprintf(name, sizeof(name), "%s.car", car);
    fn(name);
}

void CheckWeatherResource(void) {
    const char* contest = gRaceEventInfo->node->GetValue("weather");
    const char* res = "none";
    ValueTable* table = TryLoadValueTable("weather.val");
    if (table) {
        res = table->FindChild("weather")->GetValue("res");
        FreeValueTable(table);
    }
    if (strcasecmp(res, contest)) {
        GamePanic("game: weather mismatch (contest=%s,resource=%s)", contest, res);
    }
}

void QueueTrackResources(void) {
    if (gHasTrackResource) {
        QueueResourceSet(gRaceTrackResource);
    }
    QueueResourceSet(gTrackFileName);
    if (gHasTrackWeather) {
        QueueResourceSet(gTrackWeatherFileName);
    }
    fn_801DCDA0();
}

void ReleaseTrackResources(void) {
    FreeTrackHeightfield();
    ReleaseResourceSet(gTrackFileName);
    if (gHasTrackResource) {
        ReleaseResourceSet(gRaceTrackResource);
    }
    if (gHasTrackWeather) {
        ReleaseResourceSet(gTrackWeatherFileName);
    }
}

void WaitForTrackResources(void) {
    WaitForResourceSet(gTrackFileName);
    if (gHasTrackResource) {
        WaitForResourceSet(gRaceTrackResource);
    }
    if (gHasTrackWeather) {
        WaitForResourceSet(gTrackWeatherFileName);
    }
}

void PreloadTrack(RaceSetup* rs) {
    fn_802E3D00();
    SafeSprintf(gTrackFileName, sizeof(gTrackFileName), "%s.trk", rs->track);
    gRaceEventInfo = GetEvent(rs->opts.event);
    const char* res = gRaceEventInfo->node->GetString("resource", NULL);
    if (res) {
        gHasTrackResource = 1;
        SafeSprintf(gRaceTrackResource, sizeof(gRaceTrackResource), "%s_%s.trk", rs->track, res);
    } else {
        gHasTrackResource = 0;
        SafeSprintf(gRaceTrackResource, sizeof(gRaceTrackResource), "%s.trk", rs->track);
    }
    const char* weather = gRaceEventInfo->node->GetValue("weather");
    gHasTrackWeather = strcasecmp(weather, "none") != 0;
    if (gHasTrackWeather) {
        SafeSprintf(gTrackWeatherFileName, sizeof(gTrackWeatherFileName), "%s_%s.trk", rs->track, weather);
    } else {
        gTrackWeatherFileName[0] = 0;
    }
    LoadTimerBegin("preload_track", 1, 1, 45345.0f);
    LoadSoundSamples("racesnd.res");
    gRaceSpeechBank = SpuQueueLoadBank("speech");
    LoadTimerProgress();
}

void UnloadTrackData(RaceSetup* rs) {
    UnloadAudioBankQueue(gRaceSpeechBank);
    gRaceSpeechBank = 0;
    ReleaseSoundSamples();
    RoadSoundRaceLoad();
    gRaceEventInfo = 0;
    gHasTrackResource = 0;
    gHasTrackWeather = 0;
    gTrackFileName[0] = 0;
    gTrackWeatherFileName[0] = 0;
    gRaceTrackResource[0] = 0;
}

void QueueCarResource(const char* car) {
    if (*car) {
        ForCarResource(QueueResourceSet, car);
    }
}

void ReleaseCarResource(const char* car) {
    if (*car) {
        ForCarResource(ReleaseResourceSet, car);
    }
}

void QueueRaceTrackRes(RaceSetup* rs) { QueueTrackResources(); }

void ReleaseRaceTrackRes(RaceSetup* rs) { ReleaseTrackResources(); }

void ReleaseCarResources(RaceSetup* rs) {
    for (int i = 0; i < rs->cars.count; i++) {
        ReleaseCarResource(rs->cars.defs[i].vehicleName);
    }
}

void CheckRaceWeather(RaceSetup* rs) { CheckWeatherResource(); }

void PreloadRace(RaceSetup* rs, DAVMap* map) {
    PreloadTrack(rs);
    QueueRaceTrackRes(rs);
    FillCarsFromDavMap(rs, map);
    for (int i = 0; i < rs->cars.count; i++) {
        QueueCarResource(rs->cars.defs[i].vehicleName);
    }
    QueueResourceSet("overlays.res");
    LoadTrackMusic(rs);
    MarkRaceMusicReady(rs);
}

void UnloadRace(RaceSetup* rs) {
    ReleaseResourceSet("overlays.res");
    ReleaseCarResources(rs);
    ReleaseRaceTrackRes(rs);
    UnloadTrackData(rs);
}

char* GetTrackResourceFileName(void) { return gRaceTrackResource; }

EventInfo* GetRaceEventInfo(void) { return gRaceEventInfo; }
