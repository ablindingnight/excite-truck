#ifndef GAME_SAFEDELETE_H
#define GAME_SAFEDELETE_H
// Delete and clear a pointer (ten units carried their own copy).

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
