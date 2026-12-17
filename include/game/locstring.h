#ifndef GAME_LOCSTRING_H
#define GAME_LOCSTRING_H
// A localised string looked up by key and cached (locale.cpp): Get() re-fetches the text after a language
// change (gLocaleVersion counts them). One declaration for every unit (port ODR work, 2026-11-16).
#include "game/common.h"

class LocString {
public:
    LocString(const char* k);  // locale.cpp
    const char* Get(void);
    void Refresh(void);
    void Update(void);

    const char* key;   // offset 0x0
    const char* text;  // offset 0x4
    u32 version;       // offset 0x8: the localisation version the text was fetched for
};

extern "C" {
void ResolveLocString(LocString* localized);  // fetches the text again
}

extern u32 gLocaleVersion;  // localisation version (locale.cpp)

inline void LocString::Refresh(void) { ResolveLocString(this); }

inline const char* LocString::Get(void) {
    if (version != gLocaleVersion) {
        ResolveLocString(this);
    }
    return text;
}

inline void LocString::Update(void) {
    if (version != gLocaleVersion) {
        ResolveLocString(this);
    }
}

#endif
