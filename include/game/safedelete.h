#ifndef GAME_SAFEDELETE_H
#define GAME_SAFEDELETE_H
// Delete and clear a pointer. Seven units' own copies moved here (awards, gmat, objplace, ovlayout, tedash, tree,
// xlobj); betarace and skagbag keep local ones.

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

template <class T>
void SafeDeleteArray(T*& p) {
    if (p) {
        delete[] p;
        p = 0;
    }
}

#endif
