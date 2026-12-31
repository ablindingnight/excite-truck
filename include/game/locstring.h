#ifndef GAME_LOCSTRING_H
#define GAME_LOCSTRING_H
// Cached localised string looked up by key (locale.cpp); Get() refreshes whenever gLocaleVersion changes.
#include "game/common.h"

// Cached text, lookup key and locale version kept by callers such as the race HUD and Crush results.
class LocString {
public:
    LocString(const char* k);  // locale.cpp
    const char* Get(void);
    void Refresh(void);
    void Update(void);

    // Borrowed lookup key. A missing translation displays the key itself and leaves the cached version unchanged.
    const char* key;   // offset 0x0
    // Cached translation or the key if lookup failed. Get resolves it again when the locale version differs.
    const char* text;  // offset 0x4
    u32 version;       // offset 0x8: the localisation version the text was fetched for
};

void ResolveLocString(LocString* localized);  // fetches the text again

extern u32 gLocaleVersion;  // localisation version (locale.cpp)

// Unused explicit refresh. Looks up the key again and falls back to the key itself on a miss.
inline void LocString::Refresh(void) { ResolveLocString(this); }

// Returns the cached text, looked up again if the locale version changed. A miss gives the key and is retried.
inline const char* LocString::Get(void) {
    if (version != gLocaleVersion) {
        ResolveLocString(this);
    }
    return text;
}

// Resolves the string again only when its version differs from the current locale version.
inline void LocString::Update(void) {
    if (version != gLocaleVersion) {
        ResolveLocString(this);
    }
}

#endif
