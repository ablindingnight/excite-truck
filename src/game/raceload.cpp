// Race resource loading: fills the racer slots from the chosen drivers and
// vehicles (plus "Trailer" slots), builds the track/resource/weather .trk names for the event and
// loads/unloads the track, car and overlay resources.
// PreloadRace is the entry point; it also queues the sound resources, then waits for and unloads them.
// Talks to: gamedo (caller), res, driver, spubank, menumus, loadtimer, heightfld.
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

// Fills each car's vehicle and driver names and type: computer, or player (with the player number in the low 2 bits
// of flags) when the driver belongs to a league player. Option bit 0x1000 turns the second half into trailers and
// 0x400 appends one trailer car per car. No event type has either bit, so neither runs; the 0x400 trailers would
// copy tmp's unset qualTime.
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

// Queues the track's resource sets: gRaceTrackResource if gHasTrackResource, gTrackFileName, gTrackWeatherFileName if
// gHasTrackWeather, then QueueTrackHeightfield().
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

// Builds the file names: <track>.trk, <track>_<resource>.trk if the event has a resource (else <track>.trk), and
// <track>_<weather>.trk if the weather is not "none". Starts the race sound samples and the speech bank loading.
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

// Unloads gRaceSpeechBank and zeroes it, calls ReleaseSoundSamples and RoadSoundRaceUnload, and clears gRaceEventInfo,
// gHasTrackResource, gHasTrackWeather and the three track file name strings. rs is not used.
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

// Queues the optional event set, base track and any weather set from preload, then queues the heightfield.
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

// Starts loading everything for a race: the track, each car's .car resource, the overlays and the music.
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

// Releases the overlay, car and track resources, the race samples and the speech bank.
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
