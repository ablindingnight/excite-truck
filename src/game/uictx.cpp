// UI contexts (0x8022E9E0-0x8022F248): the stack of UI drawing contexts (a 2D transform plus fade
// values) pushed while menus draw, with pooled allocation for the contexts and stack nodes. Names
// are guesses apart from the messages.
#include "game/common.h"
#include "game/pool.h"

void* operator new(size_t size, const char* tag);

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
}

f32 Dot(f32 a0, f32 b0, f32 a1, f32 b1, f32 a2, f32 b2);  // a0*b0 + a1*b1 + a2*b2 (modeinl.cpp)

#include "game/uicontext.h"


class cnode {
public:
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);

    UIContext* ctx;  // offset 0x0
    cnode* next;     // offset 0x4
};

struct UIContextTracker {
    cnode* head;  // offset 0x0
    cnode* top;   // offset 0x4
};

ModuleTag lbl_8055EFE8;
u32 lbl_8055EFF0 = ARGB(0x7F, 0, 0, 0);
int gUIContextNodePoolUsers;             // cnode pool users
Pool* gUIContextNodePool;        // cnode pool
int gUIContextPoolUsers;             // UIContext pool users
Pool* gUIContextPool;        // UIContext pool
UIContextTracker* gUIContextTrackerPtr;

void* cnode::operator new(size_t size, const char* tag) {
    if (gUIContextNodePoolUsers == 0) {
        gUIContextNodePool = new ("cnode::pool") Pool("cnode::pool", 0x20, 8);
    }
    void* node = gUIContextNodePool->Alloc();
    if (node) {
        gUIContextNodePoolUsers++;
    }
    return node;
}

void cnode::operator delete(void* p) {
    gUIContextNodePool->Free(p);
    if (--gUIContextNodePoolUsers == 0) {
        delete gUIContextNodePool;
        gUIContextNodePool = NULL;
    }
}

void* UIContext::operator new(size_t size, const char* tag) {
    if (gUIContextPoolUsers == 0) {
        gUIContextPool = new ("UIContext::pool") Pool("UIContext::pool", 0x20, 0x3C);
    }
    void* ctx = gUIContextPool->Alloc();
    if (ctx) {
        gUIContextPoolUsers++;
    }
    return ctx;
}

void UIContext::operator delete(void* p) {
    gUIContextPool->Free(p);
    if (--gUIContextPoolUsers == 0) {
        delete gUIContextPool;
        gUIContextPool = NULL;
    }
}

void UIContextBegin(void) {
    if (gUIContextTrackerPtr) {
        GamePanic("UIContextBegin called twice! UIContextBegin called twice! see how annoying it is?");
    }
    gUIContextTrackerPtr = new ("UIContextTracker") UIContextTracker;
    gUIContextTrackerPtr->head = NULL;
    gUIContextTrackerPtr->top = gUIContextTrackerPtr->head;
}

extern "C" {
cnode* GetStackBottomNode(void);
void PopUIContextNode(cnode* n);
}

void UIContextEnd(void) {
    if (gUIContextTrackerPtr->top) {
        DebugPrint("UIcontext: Some contexts not popped.  Freeing memory now.");
        for (cnode* n = GetStackBottomNode(); n; n = GetStackBottomNode()) {
            PopUIContextNode(gUIContextTrackerPtr->top);
        }
        delete gUIContextTrackerPtr->top;
        gUIContextTrackerPtr->top = NULL;
        gUIContextTrackerPtr->head = NULL;
    }
    delete gUIContextTrackerPtr;
    gUIContextTrackerPtr = NULL;
}

extern "C" {

// Returns the node below the top of the stack.
cnode* GetStackBottomNode(void) {
    cnode* n = gUIContextTrackerPtr->head;
    if (!n) {
        return NULL;
    }
    cnode* top = gUIContextTrackerPtr->top;
    if (n == top) {
        return NULL;
    }
    while (n->next != top) {
        n = n->next;
    }
    return n;
}

cnode* CreateUIContextNode(UIContext* ctx) {
    cnode* n = new ("cnode") cnode;
    n->ctx = ctx;
    n->next = NULL;
    return n;
}

void AppendNodeToUIList(UIContext* ctx) {
    cnode* n = CreateUIContextNode(ctx);
    if (gUIContextTrackerPtr->top == NULL) {
        gUIContextTrackerPtr->head = n;
        gUIContextTrackerPtr->top = gUIContextTrackerPtr->head;
    } else {
        gUIContextTrackerPtr->top->next = n;
        gUIContextTrackerPtr->top = n;
    }
}

void PopUIContextNode(cnode* n) {
    cnode* prev = GetStackBottomNode();
    if (!prev) {
        gUIContextTrackerPtr->top = NULL;
        gUIContextTrackerPtr->head = gUIContextTrackerPtr->top;
    } else {
        prev->next = NULL;
        gUIContextTrackerPtr->top = prev;
    }
    delete n;
}

void UpdateTopSlot(void) { PopUIContextNode(gUIContextTrackerPtr->top); }

UIContext* GetTopUIContext(void) {
    if (gUIContextTrackerPtr->top) {
        return gUIContextTrackerPtr->top->ctx;
    }
    return NULL;
}

UIContext* CreateUIContext(const UIXform* xf, f32 alpha) {
    UIContext* c = new ("UIContext") UIContext;
    c->xf = *xf;
    c->alpha = alpha;
    c->unk34 = 1.0f;
    c->scale = 1.0f;
    return c;
}

void DeleteUIContext(UIContext* c) { delete c; }

UIContext* CreateIdentityUIContext(void) {
    UIXform xf;
    xf.basis.m[0][0] = 1.0f;
    xf.basis.m[0][1] = 0.0f;
    xf.basis.m[0][2] = 0.0f;
    xf.basis.m[1][0] = 0.0f;
    xf.basis.m[1][1] = 1.0f;
    xf.basis.m[1][2] = 0.0f;
    xf.basis.m[2][0] = 0.0f;
    xf.basis.m[2][1] = 0.0f;
    xf.basis.m[2][2] = 1.0f;
    xf.translation.v[0] = 0.0f;
    xf.translation.v[1] = 0.0f;
    xf.translation.v[2] = 0.0f;
    return CreateUIContext(&xf, 1.0f);
}

void InterpolateTransforms(UIContext* out, const UIContext* l, const UIContext* r) {
    out->alpha = l->alpha * r->alpha;
    out->unk34 = l->unk34 * r->unk34;
    out->scale = l->scale * r->scale;
    if (out == l || out == r) {
        f32 m00 = Dot(r->xf.basis.m[0][0], l->xf.basis.m[0][0], r->xf.basis.m[1][0], l->xf.basis.m[0][1], r->xf.basis.m[2][0], l->xf.basis.m[0][2]);
        f32 m10 = Dot(r->xf.basis.m[0][0], l->xf.basis.m[1][0], r->xf.basis.m[1][0], l->xf.basis.m[1][1], r->xf.basis.m[2][0], l->xf.basis.m[1][2]);
        f32 m20 = Dot(r->xf.basis.m[0][0], l->xf.basis.m[2][0], r->xf.basis.m[1][0], l->xf.basis.m[2][1], r->xf.basis.m[2][0], l->xf.basis.m[2][2]);
        f32 m01 = Dot(r->xf.basis.m[0][1], l->xf.basis.m[0][0], r->xf.basis.m[1][1], l->xf.basis.m[0][1], r->xf.basis.m[2][1], l->xf.basis.m[0][2]);
        f32 m11 = Dot(r->xf.basis.m[0][1], l->xf.basis.m[1][0], r->xf.basis.m[1][1], l->xf.basis.m[1][1], r->xf.basis.m[2][1], l->xf.basis.m[1][2]);
        f32 m21 = Dot(r->xf.basis.m[0][1], l->xf.basis.m[2][0], r->xf.basis.m[1][1], l->xf.basis.m[2][1], r->xf.basis.m[2][1], l->xf.basis.m[2][2]);
        f32 m02 = Dot(r->xf.basis.m[0][2], l->xf.basis.m[0][0], r->xf.basis.m[1][2], l->xf.basis.m[0][1], r->xf.basis.m[2][2], l->xf.basis.m[0][2]);
        f32 m12 = Dot(r->xf.basis.m[0][2], l->xf.basis.m[1][0], r->xf.basis.m[1][2], l->xf.basis.m[1][1], r->xf.basis.m[2][2], l->xf.basis.m[1][2]);
        f32 m22 = Dot(r->xf.basis.m[0][2], l->xf.basis.m[2][0], r->xf.basis.m[1][2], l->xf.basis.m[2][1], r->xf.basis.m[2][2], l->xf.basis.m[2][2]);
        out->xf.basis.m[0][0] = m00;
        out->xf.basis.m[1][0] = m10;
        out->xf.basis.m[2][0] = m20;
        out->xf.basis.m[0][1] = m01;
        out->xf.basis.m[1][1] = m11;
        out->xf.basis.m[2][1] = m21;
        out->xf.basis.m[0][2] = m02;
        out->xf.basis.m[1][2] = m12;
        out->xf.basis.m[2][2] = m22;
    } else {
        out->xf.basis.m[0][0] = Dot(r->xf.basis.m[0][0], l->xf.basis.m[0][0], r->xf.basis.m[1][0], l->xf.basis.m[0][1], r->xf.basis.m[2][0], l->xf.basis.m[0][2]);
        out->xf.basis.m[1][0] = Dot(r->xf.basis.m[0][0], l->xf.basis.m[1][0], r->xf.basis.m[1][0], l->xf.basis.m[1][1], r->xf.basis.m[2][0], l->xf.basis.m[1][2]);
        out->xf.basis.m[2][0] = Dot(r->xf.basis.m[0][0], l->xf.basis.m[2][0], r->xf.basis.m[1][0], l->xf.basis.m[2][1], r->xf.basis.m[2][0], l->xf.basis.m[2][2]);
        out->xf.basis.m[0][1] = Dot(r->xf.basis.m[0][1], l->xf.basis.m[0][0], r->xf.basis.m[1][1], l->xf.basis.m[0][1], r->xf.basis.m[2][1], l->xf.basis.m[0][2]);
        out->xf.basis.m[1][1] = Dot(r->xf.basis.m[0][1], l->xf.basis.m[1][0], r->xf.basis.m[1][1], l->xf.basis.m[1][1], r->xf.basis.m[2][1], l->xf.basis.m[1][2]);
        out->xf.basis.m[2][1] = Dot(r->xf.basis.m[0][1], l->xf.basis.m[2][0], r->xf.basis.m[1][1], l->xf.basis.m[2][1], r->xf.basis.m[2][1], l->xf.basis.m[2][2]);
        out->xf.basis.m[0][2] = Dot(r->xf.basis.m[0][2], l->xf.basis.m[0][0], r->xf.basis.m[1][2], l->xf.basis.m[0][1], r->xf.basis.m[2][2], l->xf.basis.m[0][2]);
        out->xf.basis.m[1][2] = Dot(r->xf.basis.m[0][2], l->xf.basis.m[1][0], r->xf.basis.m[1][2], l->xf.basis.m[1][1], r->xf.basis.m[2][2], l->xf.basis.m[1][2]);
        out->xf.basis.m[2][2] = Dot(r->xf.basis.m[0][2], l->xf.basis.m[2][0], r->xf.basis.m[1][2], l->xf.basis.m[2][1], r->xf.basis.m[2][2], l->xf.basis.m[2][2]);
    }
    out->xf.translation.v[0] = l->xf.translation.v[0] + r->xf.translation.v[0];
    out->xf.translation.v[1] = l->xf.translation.v[1] + r->xf.translation.v[1];
    out->xf.translation.v[2] = l->xf.translation.v[2] + r->xf.translation.v[2];
}

}  // extern "C"
