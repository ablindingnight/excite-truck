#ifndef GAME_CAMVIEW_H
#define GAME_CAMVIEW_H

#include "game/camrec.h"

// One of four recent hits for a view, written by dmginfo and trailer and read by the racing HUD.
struct WorldHitInfo {
    // Car index in a damage slot. A negative id skips the car lookup. The trailer pass is unused here.
    s32 id;              // offset 0x0
    // Unread hit age stays zero. No normal slot gets a valid ID and the trailer override never runs.
    f32 age;             // offset 0x4
    // Hit car damage, or zero for a negative ID. This build skips trailer updates and dashboard rows for these hits.
    f32 damage;          // offset 0x8
    // Unused hit display value. Empty slots leave it untouched. No shipped event enables trailer hits or the HUD rows.
    f32 display_damage;  // offset 0xC
    // Unread damage amount stays zero. Only the unused trailer path would substitute damage minus displayed damage.
    f32 amount;          // offset 0x10
    // Unused hit slots get zero. The racing HUD test for KILLED (10 through 12) never runs because flag 0x20 is clear.
    s32 damage_state;    // offset 0x14
};

// One player's view in the state packet (0xE0 bytes). The camera manager fills the pose, the projection, the viewport
// rect and what the camera follows; phystask adds the button event, dmginfo the hits and weather the lightning.
struct CamView {
    // View pose: CamRec::pose blended from lastPose (blimp: unblended), near plane lifted (not blimp, saved pose).
    ValMatrix pose;  // offset 0x0
    // Tracking FOV in radians used to set nearZ. The interlude camera path never runs here.
    f32 fov;         // offset 0x30
    f32 tanHalf;     // offset 0x34, tan of half the view angle
    s32 x;           // offset 0x38, viewport rect (split screen)
    // Viewport top in pixels. Normal views fill columns top to bottom. An interlude camera clears it to zero.
    s32 y;           // offset 0x3C
    // View width in pixels, the divisor for near-plane half height. The interlude camera clears it after layout.
    s32 w;           // offset 0x40
    // View height in pixels. Its ratio to width scales the vertical near-plane extent. The interlude camera clears it.
    s32 h;           // offset 0x44
    // Near clip distance. It falls from 3 to 0.5 as FOV rises from 22.5 to 67.5 degrees and clamps outside that range.
    f32 nearZ;       // offset 0x48
    // Far clip distance for projection and precipitation. Multiple views use 80% of the single-view distance.
    f32 farZ;        // offset 0x4C
    // Glare from jump blend or direction-scaled chase rumble. Pausing or using an interlude camera leaves it zero.
    f32 rumble;      // offset 0x50
    // Normally -1 since no US TV camera sets focus_blur. Interlude cameras clear it to zero. The focus hook is empty.
    f32 focus_distance;         // offset 0x54
    // Tracking copies the camera mode here. Blimp and saved pose skip the ground lift in AdjustCameraNearPlane.
    s32 modeB;       // offset 0x58
    // Camera tracking copies w1C here and the interlude writes 11. No game code reads this mode.
    s32 modeA;       // offset 0x5C
    // Car index used by GetViewCar and the damage pass. Tracking copies the target and interludes set their own.
    s32 car;         // offset 0x60
    // Holds a camera or car ground hint. No game code reads this slot. The view target goes in car.
    s16 carId;       // offset 0x64
    u8 pad66[2];
    // Mask 4 shows the target car shadow. The US camera modes in use leave dashboard mask 8 clear.
    s32 flags;       // offset 0x68
    // A changed count delivers the latest button event once per view. Multiple posts before polling share one ID slot.
    s32 button_event_count;  // offset 0x6C
    // Button event type in the high 16 bits and argument in the low 16. The separate event count gates delivery.
    u32 button_event_id;     // offset 0x70
    // Four damage entries for this view. A trailer can replace slot zero after matching trailer ids are cleared.
    WorldHitInfo hits[4];    // offset 0x74
    // Weather state 2 sets this to a quarter of flash for the sky and bolt. State 3 still flashes but clears this
    // value.
    f32 lightning;   // offset 0xD4
    // The white flash uses half the first view's intensity. Lightning tint uses the current view at full scale.
    f32 flash;       // offset 0xD8
    // Y rotation of the lightning model. SetPlayerLightning takes the weather angle in case 2 and uses zero otherwise.
    f32 angle;       // offset 0xDC
};

#endif
