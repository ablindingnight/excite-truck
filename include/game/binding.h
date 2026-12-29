#ifndef GAME_BINDING_H
#define GAME_BINDING_H
// An input binding holds the control type, pad, button or key code, and latch.

// One control: kind (1 key, 2 stick axis, 3 button, 4 direction bit, 5 mouse axis, 6 mouse button), the
// pad it reads and the control index.
// Binding::type and BindEntry::type: what kind of control a binding reads. Named after gBindEntries' rows
// (Key_*, Joy *, Button *, POV *, M *); no row has type 6, which reads gMouse's buttons.
enum BindType {
    kBindKey = 1,          // a keyboard key (Binding::key)
    kBindPadAxis = 2,      // a pad axis, one direction or a full range (code 0-31)
    kBindPadButton = 3,    // a numbered pad button (code 0-31)
    kBindPov = 4,          // pad directions (Binding::bits)
    kBindMouseAxis = 5,    // a mouse axis, one direction or a full range (code 0-7)
    kBindMouseButton = 6   // a mouse button (code 0-2)
};
// Input assignment used by PhysDriver buttons. Stores the input type and pad,
// a code, bit mask or key in shared storage, and a latch flag.
struct Binding {
    // A failed name lookup sets type to zero. IsBindingJustPressed ignores types outside 1 through 6.
    int type;  // offset 0x0
    // Selects the current pad slot. Previous-input checks swap in the old sample except for key bindings.
    int pad;   // offset 0x4
    union {
        int code;  // CopyBindingEntry also writes the POV direction bits through this member.
        unsigned int bits;  // kind 4: the direction bits
        // For kBindKey, CopyBindingEntry saves the low byte of code. FindMatchingBindingEntry compares that byte.
        unsigned char key;
    };                     // offset 0x8
    // Suppresses repeat presses until IsBindingJustPressed sees a release on a supported binding.
    unsigned char latched;  // offset 0xC
};

void InitializeJoyStatus(int reset);
void LoadInputBinding(Binding* binding, const char* key, int section);
void SaveBinding(Binding* binding, const char* key, int section);
void ResetInputBindState(void);
int FindValidInputBinding(Binding* out);
void BindInputKey(const char* key, const char* name, int section);
void GetBindingText(char* out, int len, Binding* binding);
void EnableKeyboardBindings(void);
float GetJoystickAxisValue(const Binding* binding);
int IsBindingPressed(const Binding* binding);
int IsBindingJustPressed(Binding* binding);
int IsDigitalBinding(Binding* binding);
int ControlExists(const Binding* binding);
void BindInputByIndex(Binding* binding, int i);  // the i-th input the controls screen offers
void BindInputToDevice(Binding* binding, const char* name);

#endif
