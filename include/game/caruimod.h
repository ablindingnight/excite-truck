#ifndef GAME_CARUIMOD_H
#define GAME_CARUIMOD_H
// Truck previews for selection, Versus roll call and unlocks. The position control supplies the camera
// with the area reserved for the truck on selection screens.
#include "game/common.h"
#include "game/menucustomview.h"
#include "game/menustate.h"
#include "revolution/MTX/mtxtypes.h"

class CarUIModel;

// CarUIScreen control. Camera uses its bounds when active. Enter sets active and Exit clears it.
class CarUIState : public UICustomControl {
public:
    // Starts the control inactive so the camera skips its bounds until activation.
    CarUIState(void) { active = 0; }
    // Lets the control be destroyed without calling Exit or clearing active first.
    virtual ~CarUIState(void) {}
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Draw(void);

    // Selection uses the active rectangle to adjust camera distance and position. Unlocks ignore it.
    u8 active;  // offset 0x18
};

// Truck preview for garage selection, Versus roll call and unlocks. Tracks loading, camera and paint.
class CarUIScreen : public MenuCustomView {
public:
    CarUIScreen(int m);
    virtual ~CarUIScreen(void);
    virtual void Load(const char* name);
    virtual void Reset(void);
    virtual void Update(int x, int y, int w, int h, f32 dt);
    virtual void PreDraw(void);
    virtual void Draw(void);
    virtual int HandleKey(void);
    virtual void Close(void);
    void Init(const char* view);
    void LoadView(const char* view);
    void Camera(int x, int y, int w, int h, f32 yaw, f32 pitch);
    void Activate(void);
    void Deactivate(void);
    void UnloadModel(void);
    int ModelLoaded(void);
    void SetAnim(u32 a);
    void SetShine(u8 a);
    void DrawLights(void);
    void DrawFloor(f32 a, u32 color);

    // Order in which previews opened. The first advances the shared clock. Unused: the track view
    // would use that order to find each truck.
    s32 index;            // offset 0x4
    // Truck model for this preview. Unused: the track view would copy its setup to the miniature world.
    CarUIModel* model;    // offset 0x8
    // Target packed color. A newly loaded model starts at this color. Later changes restart the transition.
    u32 anim;             // offset 0xC
    // Requested chassis. While this preview holds files, a new request waits more than 0.45 seconds.
    char carName[0x20];   // offset 0x10
    // The preview is waiting to start a truck load. The wait ends on the first attempt, even if it fails.
    u8 pending;           // offset 0x30
    // Time of the latest request, backdated to -10000 seconds for an immediate start if no files are held.
    f32 requestTime;      // offset 0x34
    // Car name saved when requesting the .car file. Once ready, the model load and shine lookup use that saved name.
    char loadName[0x20];  // offset 0x38
    // Name of the pending .car resource. A failed request clears it. Once ready, the name moves to loaded.
    char loading[0x20];   // offset 0x58
    // Name held for ReleaseLoader. A ready replacement takes it from loading, and deactivation clears the first byte.
    char loaded[0x20];    // offset 0x78
    // Preview clock. Starts at 1.5 seconds. The camera starts turning when this exceeds two seconds.
    f32 time;             // offset 0x98
    // Camera tilt starts at 0.197 radians. Once the camera turns, it eases toward the same value.
    f32 pitch;            // offset 0x9C
    // Camera heading starts at 2.452 radians. After half a second it advances one turn per 15 seconds.
    f32 yaw;              // offset 0xA0
    // Activation sets this to 0.059 alongside the starting view angles. No camera calculation reads it.
    f32 unkA4;            // offset 0xA4
    // Viewer camera, rebuilt by Camera from yaw and pitch around gCarUICameraTarget (raised clear of the ground).
    ValMatrix cam;            // offset 0xA8
    // Init sets this controller slot to -1. Garage and CarSel write it, but nothing reads it back.
    s32 slot;            // offset 0xD8
    // Show a black silhouette in place of coloured fog. When the truck loads, use the latest
    // lock status from the selection screen. Sparks can still appear.
    u8 tint;              // offset 0xDC
    // Garage and roll call request a black tint for a locked car. The preview takes the request when loading finishes.
    bool nextTint;          // offset 0xDD
    // Never read or written by name; meaning unknown (s32 after nextTint).
    s32 unkE0;            // offset 0xE0
    // Selection draws cc_back.mod in two layers. Unlocks have no backdrop. The unused track view would
    // draw the whole sky, then its second layer after the truck.
    s32 bg;               // offset 0xE4
    // Tile texture for the circular unlock floor. Loaded for both views and released on destruction.
    s32 tex;              // offset 0xE8
    // Preview distance defaults to 6. An active view rectangle can override it using the smaller angular span.
    f32 dist;             // offset 0xEC
    // The menu requests no named view, so the extra camera shift stays zero in all three directions.
    ValVec3 camOffset;        // offset 0xF0
    // When active, this control marks the rectangle for the selection camera. Unlocks ignore it.
    CarUIState state;     // offset 0xFC
    // Vehicle flag bit 2 enables menu particles and stunt fog. Tint suppresses this fog in the main draw.
    u8 shine;             // offset 0x118
    // Menu floor fog advances by a quarter of frame time. Above 0.5 the next step resets it randomly to 0.2-0.3.
    f32 floor_effect_phase;           // offset 0x11C
    // Selects the reflective unlock floor and four shadows or the selection backdrop and one shadow.
    s32 mode;             // offset 0x120
};

#endif
