// UI contexts (0x8022E9E0-0x8022F248): the stack of UI drawing contexts (a 2D transform plus fade
// values) pushed while menus draw, with pooled allocation for the contexts and stack nodes. Names
// are guesses apart from the messages.
// Pool "UIContext::pool". Talks to: uidraw, gtext, gart, uianime.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/pool.h"



// Kept here because including dot.h changes CombineUIContexts on Wii.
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
cnode* GetNodeBelowTop(void);
void PopUIContextNode(cnode* n);
}

void UIContextEnd(void) {
    if (gUIContextTrackerPtr->top) {
        DebugPrint("UIcontext: Some contexts not popped.  Freeing memory now.");
        for (cnode* n = GetNodeBelowTop(); n; n = GetNodeBelowTop()) {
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
cnode* GetNodeBelowTop(void) {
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
    cnode* prev = GetNodeBelowTop();
    if (!prev) {
        gUIContextTrackerPtr->top = NULL;
        gUIContextTrackerPtr->head = gUIContextTrackerPtr->top;
    } else {
        prev->next = NULL;
        gUIContextTrackerPtr->top = prev;
    }
    delete n;
}

void PopUIContext(void) { PopUIContextNode(gUIContextTrackerPtr->top); }

UIContext* GetTopUIContext(void) {
    if (gUIContextTrackerPtr->top) {
        return gUIContextTrackerPtr->top->ctx;
    }
    return NULL;
}

UIContext* CreateUIContext(const ValMatrix* xform, f32 alpha) {
    UIContext* c = new ("UIContext") UIContext;
    c->xf = *xform;
    c->alpha = alpha;
    c->height_scale = 1.0f;
    c->scale = 1.0f;
    return c;
}

void DeleteUIContext(UIContext* context) { delete context; }

UIContext* CreateIdentityUIContext(void) {
    ValMatrix xf;
    xf.rot.Identity();
    xf.pos.x = 0.0f;
    xf.pos.y = 0.0f;
    xf.pos.z = 0.0f;
    return CreateUIContext(&xf, 1.0f);
}

void CombineUIContexts(UIContext* out, const UIContext* l, const UIContext* r) {
    out->alpha = l->alpha * r->alpha;
    out->height_scale = l->height_scale * r->height_scale;
    out->scale = l->scale * r->scale;
    if (out == l || out == r) {
        f32 m00 = Dot(r->xf.rot.x.x, l->xf.rot.x.x, r->xf.rot.y.x, l->xf.rot.x.y, r->xf.rot.z.x, l->xf.rot.x.z);
        f32 m10 = Dot(r->xf.rot.x.x, l->xf.rot.y.x, r->xf.rot.y.x, l->xf.rot.y.y, r->xf.rot.z.x, l->xf.rot.y.z);
        f32 m20 = Dot(r->xf.rot.x.x, l->xf.rot.z.x, r->xf.rot.y.x, l->xf.rot.z.y, r->xf.rot.z.x, l->xf.rot.z.z);
        f32 m01 = Dot(r->xf.rot.x.y, l->xf.rot.x.x, r->xf.rot.y.y, l->xf.rot.x.y, r->xf.rot.z.y, l->xf.rot.x.z);
        f32 m11 = Dot(r->xf.rot.x.y, l->xf.rot.y.x, r->xf.rot.y.y, l->xf.rot.y.y, r->xf.rot.z.y, l->xf.rot.y.z);
        f32 m21 = Dot(r->xf.rot.x.y, l->xf.rot.z.x, r->xf.rot.y.y, l->xf.rot.z.y, r->xf.rot.z.y, l->xf.rot.z.z);
        f32 m02 = Dot(r->xf.rot.x.z, l->xf.rot.x.x, r->xf.rot.y.z, l->xf.rot.x.y, r->xf.rot.z.z, l->xf.rot.x.z);
        f32 m12 = Dot(r->xf.rot.x.z, l->xf.rot.y.x, r->xf.rot.y.z, l->xf.rot.y.y, r->xf.rot.z.z, l->xf.rot.y.z);
        f32 m22 = Dot(r->xf.rot.x.z, l->xf.rot.z.x, r->xf.rot.y.z, l->xf.rot.z.y, r->xf.rot.z.z, l->xf.rot.z.z);
        out->xf.rot.x.x = m00;
        out->xf.rot.y.x = m10;
        out->xf.rot.z.x = m20;
        out->xf.rot.x.y = m01;
        out->xf.rot.y.y = m11;
        out->xf.rot.z.y = m21;
        out->xf.rot.x.z = m02;
        out->xf.rot.y.z = m12;
        out->xf.rot.z.z = m22;
    } else {
        out->xf.rot.x.x = Dot(r->xf.rot.x.x, l->xf.rot.x.x, r->xf.rot.y.x, l->xf.rot.x.y, r->xf.rot.z.x, l->xf.rot.x.z);
        out->xf.rot.y.x = Dot(r->xf.rot.x.x, l->xf.rot.y.x, r->xf.rot.y.x, l->xf.rot.y.y, r->xf.rot.z.x, l->xf.rot.y.z);
        out->xf.rot.z.x = Dot(r->xf.rot.x.x, l->xf.rot.z.x, r->xf.rot.y.x, l->xf.rot.z.y, r->xf.rot.z.x, l->xf.rot.z.z);
        out->xf.rot.x.y = Dot(r->xf.rot.x.y, l->xf.rot.x.x, r->xf.rot.y.y, l->xf.rot.x.y, r->xf.rot.z.y, l->xf.rot.x.z);
        out->xf.rot.y.y = Dot(r->xf.rot.x.y, l->xf.rot.y.x, r->xf.rot.y.y, l->xf.rot.y.y, r->xf.rot.z.y, l->xf.rot.y.z);
        out->xf.rot.z.y = Dot(r->xf.rot.x.y, l->xf.rot.z.x, r->xf.rot.y.y, l->xf.rot.z.y, r->xf.rot.z.y, l->xf.rot.z.z);
        out->xf.rot.x.z = Dot(r->xf.rot.x.z, l->xf.rot.x.x, r->xf.rot.y.z, l->xf.rot.x.y, r->xf.rot.z.z, l->xf.rot.x.z);
        out->xf.rot.y.z = Dot(r->xf.rot.x.z, l->xf.rot.y.x, r->xf.rot.y.z, l->xf.rot.y.y, r->xf.rot.z.z, l->xf.rot.y.z);
        out->xf.rot.z.z = Dot(r->xf.rot.x.z, l->xf.rot.z.x, r->xf.rot.y.z, l->xf.rot.z.y, r->xf.rot.z.z, l->xf.rot.z.z);
    }
    out->xf.pos.x = l->xf.pos.x + r->xf.pos.x;
    out->xf.pos.y = l->xf.pos.y + r->xf.pos.y;
    out->xf.pos.z = l->xf.pos.z + r->xf.pos.z;
}

}  // extern "C"
