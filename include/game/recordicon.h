#ifndef GAME_RECORDICON_H
#define GAME_RECORDICON_H
// The truck icon of a record row, a layout Custom control: Best Stunts (frname.cpp) and an event's records box
// (recscreen.cpp). The Best Times screen has its own (carpick.cpp CarIconWidget).
#include "game/common.h"
#include "game/caricontable.h"
#include "game/gart.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/vehchoice.h"

// Each unit that includes this gets its own copy (frname and recscreen each have one).
namespace {
// RecordLine (frname.cpp) and ShowEventRecordsMenu use this control to draw a record's truck in its saved paint.
class RecordIcon : public UICustomControl {
public:
    // Starts hidden with no icon table and looks up caricona.art.
    RecordIcon(void) {
        icons = 0;
        visible = 0;
        art = gArtGet("caricona.art");
    }
    // Releases the icon art acquired at construction, leaving the screen's car icon table alone.
    virtual ~RecordIcon(void) { gArtForget(art); }
    virtual void Draw(void);

    // Car icon table used to find a chassis and then draw the matching entry. The screen supplies it before use.
    CarIconTable* icons;  // offset 0x18
    // The record's entry in icons: Find of its truck's chassis (an _E finds its "_e" entry).
    s32 icon;         // offset 0x1C
    // 0: Draw draws nothing (an empty row). Both screens set it to 1 once the row has a record.
    u8 visible;       // offset 0x20
    // The truck's colors[] entry for the saved paint index. It tints the car overlay after the frame is drawn.
    u32 color;        // offset 0x24
    // Holds caricona.art until destruction. Its background rectangle is six pixels larger than the car on each axis.
    gArtSet* art;          // offset 0x28
    u8 valid;         // offset 0x2C: which caricona.art picture goes behind the icon (VehicleChoice.extreme: 0 or 1)
};

// Apply the saved vehicle/color choice without copying it.
extern "C" {
// Sets the icon from a saved choice (stats.cpp PackChoice): the truck raced, its VehicleColor trim paint index and
// _E switch (into valid). A Challenge race uses body paint, so its rows show trim (see recscreen.cpp's top).
static inline void ConfigureRecordChoice(RecordIcon* icon, const VehicleChoice& c) {
    int color = c.color;
    icon->valid = c.extreme;
    VehicleInfo* v = GetVehicle(c.vehicle);
    icon->icon = icon->icons->Find(v->chassis);
    icon->color = v->colors[color];
}

}
}  // namespace

#endif
