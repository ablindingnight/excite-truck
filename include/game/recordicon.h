#ifndef GAME_RECORDICON_H
#define GAME_RECORDICON_H
// Vehicle icon preview widget for time-record screens (used by frname and recscreen).
#include "game/common.h"
#include "game/caricontable.h"
#include "game/gart.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/vehchoice.h"

// Each unit that includes this gets its own copy (frname and recscreen each have one).
namespace {
// RecordLine and ShowEventRecordsMenu use this control to draw a car icon in the chosen color when visible.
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
    // Chassis lookup index used by both record displays to select the foreground car image when visible.
    s32 icon;         // offset 0x1C
    // Both record screens skip drawing the car icon until a record has been selected for display.
    u8 visible;       // offset 0x20
    // Vehicle palette entry selected by the saved color index. It tints the foreground car after the background draw.
    u32 color;        // offset 0x24
    // Holds caricona.art until destruction. Its background rectangle is six pixels larger than the car on each axis.
    gArtSet* art;          // offset 0x28
    u8 valid;         // offset 0x2C: which caricona.art picture goes behind the icon (VehicleChoice.extreme: 0 or 1)
};

// Apply the saved vehicle/color choice without copying it.
extern "C" {
// Sets the record icon from the chosen chassis and color and copies the extreme flag into valid.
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
