// Drawing state for menus and races. At application startup uidraw.cpp pushes an identity transform with full
// opacity and both scales at 1. This root lasts across Excite Race, Challenge, Versus and Tutorial.
// Window::DrawContent pushes the animation context for a run of visible widgets with the same animation index.
// Widgets can push a temporary context above it. Art and text use the top context. Popping restores the previous
// one and frees just the stack node. The owner keeps the context.
// CombineUIContexts multiplies opacity, height scale, overall scale and rotation, but adds positions directly.
// Stack nodes and heap contexts each have a pool of 32. Freeing the last object in a pool releases that pool.
// Talks to: uidraw, window, widgets, uianime, gart, gtext, pool.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/pool.h"



#include "game/uicontext.h"
#include "game/vec3_inl.h"
#include "game/modeinl.h"


class cnode {
public:
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);

    // The context this node holds; the stack never frees it.
    UIContext* ctx;  // offset 0x0
    // The node above this one; null on the top.
    cnode* next;     // offset 0x4
};

struct UIContextTracker {
    // Bottom node of the context stack; GetNodeBelowTop walks up from it.
    cnode* head;  // offset 0x0
    // Top node: GetTopUIContext's context; null when the stack is empty.
    cnode* top;   // offset 0x4
};

int gUIContextNodePoolUsers;             // cnode pool users
Pool* gUIContextNodePool;        // cnode pool
int gUIContextPoolUsers;             // UIContext pool users
Pool* gUIContextPool;        // UIContext pool
UIContextTracker* gUIContextTrackerPtr;

// Nodes come from a pool that is made when the first one is needed and deleted with the last.
void* cnode::operator new(size_t size, const char* tag) {
    if (gUIContextNodePoolUsers == 0) {
        gUIContextNodePool = new ("cnode::pool") Pool("cnode::pool", 0x20, sizeof(cnode));
    }
    void* node = gUIContextNodePool->Alloc();
    if (node) {
        gUIContextNodePoolUsers++;
    }
    return node;
}

// Returns the node to its pool. The last user deletes the pool.
void cnode::operator delete(void* p) {
    gUIContextNodePool->Free(p);
    if (--gUIContextNodePoolUsers == 0) {
        delete gUIContextNodePool;
        gUIContextNodePool = NULL;
    }
}

// Contexts are pooled the same way.
void* UIContext::operator new(size_t size, const char* tag) {
    if (gUIContextPoolUsers == 0) {
        gUIContextPool = new ("UIContext::pool") Pool("UIContext::pool", 0x20, sizeof(UIContext));
    }
    void* ctx = gUIContextPool->Alloc();
    if (ctx) {
        gUIContextPoolUsers++;
    }
    return ctx;
}

// Returns the context to its pool. The last user deletes the pool.
void UIContext::operator delete(void* p) {
    gUIContextPool->Free(p);
    if (--gUIContextPoolUsers == 0) {
        delete gUIContextPool;
        gUIContextPool = NULL;
    }
}

// Starts the context stack; starting it twice is a fatal error.
void UIContextBegin(void) {
    if (gUIContextTrackerPtr) {
        GamePanic("UIContextBegin called twice! UIContextBegin called twice! see how annoying it is?");
    }
    gUIContextTrackerPtr = new ("UIContextTracker") UIContextTracker;
    gUIContextTrackerPtr->head = NULL;
    gUIContextTrackerPtr->top = gUIContextTrackerPtr->head;
}

cnode* GetNodeBelowTop(void);
void PopUIContextNode(cnode* n);

// Drops any remaining nodes and frees the tracker. DebugPrint is silent. Contexts still belong to their owners.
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

// Allocates and returns an unlinked node holding the supplied context pointer with next set to null.
cnode* CreateUIContextNode(UIContext* ctx) {
    cnode* n = new ("cnode") cnode;
    n->ctx = ctx;
    n->next = NULL;
    return n;
}

// Pushes the context on top of the stack.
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

// Removes node n, which the callers pass as the top of the stack: the node below becomes the top with its next cleared,
// or the stack is emptied when none is below. Deletes n but not its context.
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

// Pops the top stack node (its context is not freed).
void PopUIContext(void) { PopUIContextNode(gUIContextTrackerPtr->top); }

// Returns the context in the top node, or null when the stack is empty.
UIContext* GetTopUIContext(void) {
    if (gUIContextTrackerPtr->top) {
        return gUIContextTrackerPtr->top->ctx;
    }
    return NULL;
}

// Makes a context with the matrix and alpha and a height scale and scale of 1.
UIContext* CreateUIContext(const ValMatrix* xform, f32 alpha) {
    UIContext* c = new ("UIContext") UIContext;
    c->xf = *xform;
    c->alpha = alpha;
    c->height_scale = 1.0f;
    c->scale = 1.0f;
    return c;
}

// Deletes a UI context; 11 calls in widgets.cpp, window.cpp and UiAnimTrack::Apply free contexts with it.
void DeleteUIContext(UIContext* context) { delete context; }

// Creates a UI context with an identity transform, full alpha and both scales set to one.
UIContext* CreateIdentityUIContext(void) {
    ValMatrix xf;
    xf.rot.Identity();
    xf.pos.x = 0.0f;
    xf.pos.y = 0.0f;
    xf.pos.z = 0.0f;
    return CreateUIContext(&xf, 1.0f);
}

// Multiplies the alphas, height scales and scales and the rotations, and adds the positions.
void CombineUIContexts(UIContext* out, const UIContext* l, const UIContext* r) {
    out->alpha = l->alpha * r->alpha;
    out->height_scale = l->height_scale * r->height_scale;
    out->scale = l->scale * r->scale;
    Mat3Mul(&out->xf.rot, &l->xf.rot, &r->xf.rot);
    AddVec3(&out->xf.pos, l->xf.pos, r->xf.pos);
}
