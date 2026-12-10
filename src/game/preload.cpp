// Preloaders (0x802C2914-0x802C2A48): objects that link themselves into a list; a pass totals their sizes,
// reserves the memory and has each one load. Names are guesses.
// Main function: LoadAllPreloaders. Used by: groundvis, tree (TreePreloader), ringchal.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" void AllocTreeShadowList(int size);

#include "game/preload.h"

ListNode* gPreloadList;
u8 gPreloadersLoaded;

Preloader::Preloader(void) {
    next = gPreloadList;
    gPreloadList = this;
}

Preloader::~Preloader(void) {
    ListNode* p;
    ListNode** pp = &gPreloadList;
    for (; (p = *pp) != 0; pp = &p->next) {
        if (p == this) {
            *pp = p->next;
            break;
        }
    }
}

extern "C" {

void LoadAllPreloaders(void) {
    int total = 0;
    for (ListNode* p = gPreloadList; p; p = p->next) {
        total += ((Preloader*)p)->Size();
    }
    AllocTreeShadowList(total);
    for (ListNode* q = gPreloadList; q; q = q->next) {
        ((Preloader*)q)->Load();
    }
    gPreloadersLoaded = 1;
}

void ResetPreloaders(void) { gPreloadersLoaded = 0; }

}  // extern "C"
