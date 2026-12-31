#ifndef GAME_CARUIMOD_H
#define GAME_CARUIMOD_H
// CarUIState tracks activation. CarUIScreen loads and draws the menu car and moves the camera around it.
// caruimod.cpp implements the control and the car view used by the garage and roll call screens.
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

    // In a track scene or mode 0, tells the camera to use the control rectangle for distance and offsets.
    u8 active;  // offset 0x18
};

// Car preview used by the garage selection and unlock screens. Owns the UI
// model and tracks loading, camera pose and animation state.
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

    // Its slot in Activate order (gCarUIViewCount); picks its mini-world car slot, and only screen 0 ticks shared time.
    s32 index;            // offset 0x4
    // The car shown (a CarUIModel, new in Init); Update hands its setup to the menu world.
    CarUIModel* model;    // offset 0x8
    // Target packed color. A newly loaded model starts at this color. Later changes restart the transition.
    u32 anim;             // offset 0xC
    // Pending chassis name. Update can request its .car file at once if unloaded. A swap waits more than 0.45 s.
    char carName[0x20];   // offset 0x10
    // Pending car load. Load starts the wait if loaded[0] is set and backdates it otherwise. Update requires > 0.45 s.
    u8 pending;           // offset 0x30
    // Time a car change was asked for. Loading starts 0.45 s later. With no car loaded it is -10000, so no wait.
    f32 requestTime;      // offset 0x34
    // Car name saved when requesting the .car file. Once ready, the model load and shine lookup use that saved name.
    char loadName[0x20];  // offset 0x38
    // Name of the pending .car resource. A failed request clears it. Once ready, the name moves to loaded.
    char loading[0x20];   // offset 0x58
    // Name held for ReleaseLoader. A ready replacement takes it from loading, and deactivation clears the first byte.
    char loaded[0x20];    // offset 0x78
    // Camera timer starting at 1.5 seconds. Above 2 seconds yaw advances and pitch eases toward 0.197.
    f32 time;             // offset 0x98
    // Activate sets pitch to 0.197. After two seconds Update blends it toward that same value, so it stays put.
    f32 pitch;            // offset 0x9C
    // Camera yaw starts at 2.452 radians. Past time 2 it adds one turn per 15 seconds of accumulated dt.
    f32 yaw;              // offset 0xA0
    // Activation sets this to 0.059 alongside the starting view angles. No camera calculation reads it.
    f32 unkA4;            // offset 0xA4
    // Viewer camera, rebuilt by Camera from yaw and pitch around gCarUICameraTarget (raised clear of the ground).
    ValMatrix cam;            // offset 0xA8
    // Init sets this controller slot to -1. Garage and CarSel write it, but nothing reads it back.
    s32 slot;            // offset 0xD8
    // Draw uses black fog for a silhouette and skips stunt shine while this is set. A completed load copies nextTint.
    u8 tint;              // offset 0xDC
    // Garage and roll call request a black tint for a locked car. The preview takes the request when loading finishes.
    bool nextTint;          // offset 0xDD
    // Never read or written by name; meaning unknown (s32 after nextTint).
    s32 unkE0;            // offset 0xE0
    // Track scenes load the sky. Other scenes load a background only in mode zero. Both draw mask 2 for a valid handle.
    s32 bg;               // offset 0xE4
    // showtile.tex for the circular floor drawn in mode 1. The screen releases it on destruction.
    s32 tex;              // offset 0xE8
    // Preview distance defaults to 6. An active view rectangle can override it using the smaller angular span.
    f32 dist;             // offset 0xEC
    // Camera position offset. The constructor passes no view to Init, so all three components stay zero.
    ValVec3 camOffset;        // offset 0xF0
    // While this menu control is active, the camera uses its rectangle to set viewing distance and offsets.
    CarUIState state;     // offset 0xFC
    // Vehicle flag bit 2 enables menu particles and stunt fog. Tint suppresses this fog in the main draw.
    u8 shine;             // offset 0x118
    // Menu floor fog advances by a quarter of frame time. Above 0.5 the next step resets it randomly to 0.2-0.3.
    f32 floor_effect_phase;           // offset 0x11C
    // Mode 1 draws the floor and lights. Mode 0 can start the shadow alpha pass.
    s32 mode;             // offset 0x120
};

#endif
