#ifndef GAME_BINDING_H
#define GAME_BINDING_H
// An input binding (inputbind.cpp; widgets.cpp edits them): the bound control's type, pad, button/key code, and
// latch. Names are guesses. Uses builtin types only so raw-typedef units like widgets.cpp can include it.

// One control: kind (1 key, 2 stick axis, 3 button, 4 direction bit, 5 mouse axis, 6 mouse button), the
// pad it reads and the control index.
struct Binding {
    int type;  // offset 0x0
    int pad;   // offset 0x4
    union {
        int code;
        unsigned int bits;  // kind 4: the direction bits
        unsigned char key;
    };                     // offset 0x8
    unsigned char latched;  // offset 0xC
};

extern "C" {
void InitializeJoyStatus(int reset);
void SaveInputBinding(Binding* binding, const char* key, int section);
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
}

#endif
