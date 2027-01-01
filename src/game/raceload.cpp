// Race resources for Excite Race, Challenge, Versus and Tutorial. Retry, Restart and watched replays reuse them.
// 1. PreloadRace loads racesnd.res now. The speech bank call returns 1 without loading speech.
// 2. Queue the event's extra track set if named, the base track, then the weather set unless weather is "none".
//    World setup waits for those sets and loads the heightfield. gameloop.cpp checks the weather afterwards.
// 3. The reversed driver and vehicle map supplies the racers. Queue their chassis .car sets, overlays.res
//    and the race songs during preload. Unused: both trailer branches. No accepted event type sets those bits.
// 4. Physics cleanup releases the songs. On return to the menus, UnloadRace releases overlays, cars, track
//    data and samples and clears the saved event and track names.
// Talks to: gamedo, world, gameloop, driver, res, heightfld, menumus, trackmusic, spubank.
#include "game/menumus.h"
#include "game/trackmusic.h"
#include "game/driver.h"
#include <string.h>
#include "game/common.h"
#include "game/raceload.h"
#include "game/res.h"
#include "game/league.h"
#include "game/file.h"
#include "game/loadtimer.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/davmap.h"
#include "game/racesetup.h"
#include "game/configroot.h"
#include "game/strcopy.h"
#include "game/cartypes.h"
#include "game/sound.h"
#include "game/heightfld.h"
#include "game/roadsound.h"
#include "game/spubank.h"


static char gTrackFileName[64];  // track
char gRaceTrackResource[64];         // track resource
static char gTrackWeatherFileName[64];  // track weather
s32 gRaceSpeechBank;            // race sounds
u8 gHasTrackResource;               // resource track used
u8 gHasTrackWeather;               // weather track used
EventInfo* gRaceEventInfo;

// Start each slot as a computer truck. A matching player driver gets kCarPlayer and the player number in
// the low two flag bits. Unused: type bit 0x1000 would replace the second half with trailers. Bit 0x400
// would append one per original slot, copying tmp's unset qualTime.
void FillCarDefs(RaceSetup* setup) {
    CarDef* s;
    CarDef tmp;
    int i;
    RaceCars* list = &setup->cars;
    int n = list->count;

    for (i = 0, s = list->defs; i < n; s++, i++) {
        DriverInfo* d = FindDriver(s->driver);
        VehicleInfo* v = FindVehicle(s->vehicle);
        s->flags = 0;
        s->vehicle_groups = v->groups;
        s->qualTime.v = 0.0f;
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
    if (setup->opts.type & 0x1000) {
        for (i = list->count / 2; i < list->count; i++) {
            list->defs[i].type = kCarTrailer;
        }
    }
    if (setup->opts.type & 0x400) {
        tmp.type = kCarTrailer;
        SafeStrCopy(tmp.driverName, "Trailer", 64);
        SafeStrCopy(tmp.vehicleName, "", 32);
        tmp.driver = -31;
        tmp.vehicle = -31;
        tmp.flags = 0;
        tmp.vehicle_groups = 0;
        for (int i = 0; i < n; i++) {
            CarDef* trailer = &list->defs[list->count++];
            s32 vehicle = FindVehicleByFlags(1, i)->id;
            *trailer = tmp;
            trailer->vehicle = vehicle;
            SafeStrCopy(trailer->vehicleName, FindVehicle(vehicle)->chassis, 32);
        }
    }
}

// Takes the driver and vehicle of each car from the map.
void FillCarsFromDavMap(RaceSetup* setup, const DAVMap* map) {
    CarDef* car_def;
    RaceCars* list = &setup->cars;
    car_def = list->defs;

    setup->cars.count = map->num_vehicles;
    for (int i = 0; i < list->count; i++, car_def++) {
        car_def->driver = map->drivers[i];
        car_def->vehicle = map->vehicles[i];
    }
    FillCarDefs(setup);
}

// Formats the car name with a .car suffix in a 32-byte buffer and passes it to the supplied function.
void ForCarResource(void (*fn)(const char* name), const char* car) {
    char name[32];
    SafeSprintf(name, sizeof(name), "%s.car", car);
    fn(name);
}

// Panics if the event's weather value differs (ignoring case) from the "res" value of the "weather" node in
// weather.val ("none" if the file is missing). res is read after FreeValueTable releases the table.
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

// Queue the optional event set, base track and optional weather set in that order. QueueTrackHeightfield
// runs but does nothing. HeightfieldBegin loads the ground later.
void QueueTrackResources(void) {
    if (gHasTrackResource) {
        QueueResourceSet(gRaceTrackResource);
    }
    QueueResourceSet(gTrackFileName);
    if (gHasTrackWeather) {
        QueueResourceSet(gTrackWeatherFileName);
    }
    QueueTrackHeightfield();
}

// Frees the track heightfield, then releases gTrackFileName, gRaceTrackResource if gHasTrackResource and
// gTrackWeatherFileName if gHasTrackWeather.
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

// Waits for pending loads of the main track set and, when flagged,
// the extra track and weather sets.
void WaitForTrackResources(void) {
    WaitForResourceSet(gTrackFileName);
    if (gHasTrackResource) {
        WaitForResourceSet(gRaceTrackResource);
    }
    if (gHasTrackWeather) {
        WaitForResourceSet(gTrackWeatherFileName);
    }
}

// Build the track set names and load the race samples. The null stream bank returns 1 for speech.bnk.
void PreloadTrack(RaceSetup* setup) {
    fn_802E3D00();
    SafeSprintf(gTrackFileName, sizeof(gTrackFileName), "%s.trk", setup->track);
    gRaceEventInfo = GetEvent(setup->opts.event);
    const char* res = gRaceEventInfo->node->GetString("resource", NULL);
    if (res) {
        gHasTrackResource = 1;
        SafeSprintf(gRaceTrackResource, sizeof(gRaceTrackResource), "%s_%s.trk", setup->track, res);
    } else {
        gHasTrackResource = 0;
        SafeSprintf(gRaceTrackResource, sizeof(gRaceTrackResource), "%s.trk", setup->track);
    }
    const char* weather = gRaceEventInfo->node->GetValue("weather");
    gHasTrackWeather = strcasecmp(weather, "none") != 0;
    if (gHasTrackWeather) {
        SafeSprintf(gTrackWeatherFileName, sizeof(gTrackWeatherFileName), "%s_%s.trk", setup->track, weather);
    } else {
        gTrackWeatherFileName[0] = 0;
    }
    LoadTimerBegin("preload_track", 1, 1, 45345.0f);
    LoadSoundSamples("racesnd.res");
    gRaceSpeechBank = SpuQueueLoadBank("speech");
    LoadTimerProgress();
}

// Clear the bank handles, release samples and clear the cached track and event. RoadSoundRaceUnload runs
// but does nothing.
void UnloadTrackData(RaceSetup* rs) {
    UnloadAudioBankQueue(gRaceSpeechBank);
    gRaceSpeechBank = 0;
    ReleaseSoundSamples();
    RoadSoundRaceUnload();
    gRaceEventInfo = 0;
    gHasTrackResource = 0;
    gHasTrackWeather = 0;
    gTrackFileName[0] = 0;
    gTrackWeatherFileName[0] = 0;
    gRaceTrackResource[0] = 0;
}

// Queues the .car resource set for a nonempty car name.
void QueueCarResource(const char* car) {
    if (*car) {
        ForCarResource(QueueResourceSet, car);
    }
}

// Releases the .car resource set for a nonempty car name.
void ReleaseCarResource(const char* car) {
    if (*car) {
        ForCarResource(ReleaseResourceSet, car);
    }
}

// Forward to the track set queue. The setup argument is ignored.
void QueueRaceTrackRes(RaceSetup* rs) { QueueTrackResources(); }

// Frees the track heightfield and releases the base track and any event and weather sets saved for this race.
void ReleaseRaceTrackRes(RaceSetup* rs) { ReleaseTrackResources(); }

// Visits every car in the race setup and requests release of its .car resource set if the vehicle name is nonempty.
void ReleaseCarResources(RaceSetup* setup) {
    for (int i = 0; i < setup->cars.count; i++) {
        ReleaseCarResource(setup->cars.defs[i].vehicleName);
    }
}

// Stops on a weather mismatch, treating a missing weather.val as the weather named none.
void CheckRaceWeather(void) { CheckWeatherResource(); }

// Start the track and sound work, fill the car slots, queue their resources and the overlays, then request music.
void PreloadRace(RaceSetup* setup, DAVMap* map) {
    PreloadTrack(setup);
    QueueRaceTrackRes(setup);
    FillCarsFromDavMap(setup, map);
    for (int i = 0; i < setup->cars.count; i++) {
        QueueCarResource(setup->cars.defs[i].vehicleName);
    }
    QueueResourceSet("overlays.res");
    LoadTrackMusic(setup);
    MarkRaceMusicReady(setup);
}

// Release overlays, car and track sets and samples, then leave the cached race fields empty.
void UnloadRace(RaceSetup* setup) {
    ReleaseResourceSet("overlays.res");
    ReleaseCarResources(setup);
    ReleaseRaceTrackRes(setup);
    UnloadTrackData(setup);
}

// Returns the event-specific track filename when present, otherwise the base track filename.
const char* GetTrackResourceFileName(void) { return gRaceTrackResource; }

// Returns the current event information cached during track preload and cleared during unload.
EventInfo* GetRaceEventInfo(void) { return gRaceEventInfo; }
