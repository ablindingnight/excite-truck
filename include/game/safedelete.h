#ifndef GAME_SAFEDELETE_H
#define GAME_SAFEDELETE_H
// Delete and clear a pointer; betarace keeps a local copy.

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

// Deletes a non-null array and clears the caller's pointer.
template <class T>
void SafeDeleteArray(T*& p) {
    if (p) {
        delete[] p;
        p = 0;
    }
}

#endif
