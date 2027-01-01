// The US game checks for timed effects for sparks and engine fires but never plays a sequence.
// At race setup the spark system and then the fire system each look for the first entry in expseq.val.
// The table is empty. Both release it and get no sequence, so sparks cannot queue one. Engine fire also
// needs a kind of damage that no US event allows.
// Unused: with entries to check, the game would look for ones named "seq" and build a sequence of flipbooks.
// Each would start at its specified time in seconds, with an optional offset from the supplied position.
// At a flipbook's exact end time the game would still check it, but no frame would draw. Playback would
// report completion at the latest end time. Cleanup would free the sequence.
// Talks to: sparks, fire, res, valtable, flipbook.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/vec3_inl.h"
#include "game/flipbook.h"

struct FlipBook;



// One kind of effect a sequence can place.
class FXElem {
public:
    // Unused base destructor for sequence effects. FlipBookElem would release its own book first.
    virtual ~FXElem(void) {}
    virtual int IsValid(void) = 0;
    virtual f32 GetLength(void) = 0;
    virtual void Play(f32 t, const ValVec3* pos) = 0;
};

namespace {
class FlipBookElem : public FXElem {
public:
    // Unused because expseq.val has no sequences. Would look up the named flipbook with its optional config.
    FlipBookElem(ValueNode* node) {
        const char* resource = node->GetValue("resource");
        book = LoadFlipBookResource(resource, node->FindChild("config"));
    }
    // Releases the flip book reference if present and clears book.
    virtual ~FlipBookElem(void) {
        if (book) {
            ForgetFlipBook(book);
        }
        book = NULL;
    }
    // Unused validity check. The sequence factory would reject a flipbook element with no loaded book.
    virtual int IsValid(void) { return book != NULL; }
    // Unused: receives the age and shifted position even at the end, when the flipbook has run out of frames.
    virtual void Play(f32 t, const ValVec3* pos) { InterpolateFlipbookFrame(book, t, pos); }
    // Unused duration lookup for setting a sequence node's end time from its flipbook.
    virtual f32 GetLength(void) { return GetFlipBookDuration(book); }

    // Never made: expseq.val has no sequences. The element's flipbook.
    FlipBook* book;  // offset 0x4
};
}  // namespace

typedef FXElem* (*FXElemFactory)(ValueNode* node);

struct FXElemType {
    FXElemFactory create;
    const char* name;
};

// One timed element of a sequence: it starts at start, lasts as long as the element, and is placed at offset from the
// sequence's position.
class FXSeqNode {
public:
    FXSeqNode(void);
    ~FXSeqNode(void);
    int Init(ValueNode* node);

    // Seconds into the sequence. Never made: expseq.val has no sequences.
    f32 start;       // offset 0x0
    ValVec3 offset;  // offset 0x4
    FXElem* elem;    // offset 0x10
    f32 end;         // offset 0x14
};

#include "game/fxseq.h"
#include "game/mathutil.h"

FXElem* CreateFlipBookElem(ValueNode* node);



// Builds a flipbook element for CreateElem and returns null after deleting an invalid element.
FXElem* CreateFlipBookElem(ValueNode* node) {
    FXElem* elem = new ("FlipBookElem") FlipBookElem(node);
    if (elem && !elem->IsValid()) {
        delete elem;
        elem = NULL;
    }
    return elem;
}

static FXElemType gFXElemTypes[] = {
    {CreateFlipBookElem, "FlipBookElem"},
};

// Makes the element named by the node's "name" (only FlipBookElem exists); another name is a fatal error.
static FXElem* CreateElem(ValueNode* node) {
    int found = 0;
    FXElem* elem = NULL;
    const char* name = node->GetValue("name");
    if (strcasecmp(gFXElemTypes[0].name, name) == 0) {
        elem = gFXElemTypes[0].create(node);
        found = 1;
    }
    if (!found) {
        GamePanic("efx-seq: Don't recognize type %s", name);
    }
    return elem;
}

// Makes the element first, then reads start_t and the optional offset; returns 0 if the element could not be made.
int FXSeqNode::Init(ValueNode* node) {
    FXElem* effect = CreateElem(node);
    if (effect) {
        start = node->GetFloat("start_t");
        offset = node->GetVec3Or("offset", ValV3(0.0f, 0.0f, 0.0f));
        elem = effect;
        end = start + effect->GetLength();
    }
    return effect != NULL;
}

// Unused with the empty expseq.val. Would match seq names case-insensitively in both loader passes.
static int IsSeqNode(ValueNode* node) { return strcasecmp(node->GetName(), "seq") == 0; }

// Unused: the greatest of 0 and all node end times.
f32 FXSequence::GetLength(void) {
    f32 len = 0.0f;
    for (int i = 0; i < count; i++) {
        f32 end_time = nodes[i].end;
        len = MaxF(len, end_time);
    }
    return len;
}

// Reads and releases the empty table. Unused: the second pass would build one node per "seq" child.
// A missing file, no such children or a failed element gives NULL.
FXSequence* FXSequence::Load(const char* name) {
    int n;
    FXSequence* seq = NULL;
    ValueTable* table;
    ValueNode* node;
    int total;
    int k;
    int ok;
    int i;
    if (ResourceExists(name)) {
        table = LoadValueTable(name);
        n = 0;
        total = 0;
        for (;;) {
            node = table->GetChild(total);
            if (node == NULL) {
                break;
            }
            total++;
            if (IsSeqNode(node)) {
                n++;
            }
        }
        if (n) {
            seq = new ("FXSequence") FXSequence;
            seq->count = n;
            seq->nodes = new ("FXSeqNodes") FXSeqNode[n];
            k = 0;
            ok = 1;
            for (i = 0; i < total; i++) {
                ValueNode* child = table->GetChild(i);
                if (IsSeqNode(child)) {
                    if (!seq->nodes[k++].Init(child)) {
                        ok = 0;
                        break;
                    }
                }
            }
            if (ok) {
                seq->length = seq->GetLength();
            } else {
                delete[] seq->nodes;
                delete seq;
                seq = NULL;
            }
        }
        FreeValueTable(table);
    }
    return seq;
}

// Deletes the node's effect element if present and clears elem.
FXSeqNode::~FXSeqNode(void) {
    if (elem) {
        delete elem;
        elem = NULL;
    }
}

// Unused sequence node constructor. Starts with no element so a failed initialization is safe to clean up.
FXSeqNode::FXSeqNode(void) { elem = NULL; }

// Unused because expseq.val has no sequences. Would delete the node array and then the sequence.
void FXSequence::Free(void) {
    delete[] nodes;
    delete this;
}

// Unused: plays each node from start through end, passing its age. Returns 1 while t is below length.
int FXSequence::Play(f32 t, const ValVec3* pos) {
    for (int i = 0; i < count; i++) {
        FXSeqNode* n = &nodes[i];
        if (t >= n->start && t <= n->end) {
            ValVec3 effect_pos;
            AddVec3(&effect_pos, *pos, n->offset);
            n->elem->Play(t - n->start, &effect_pos);
        }
    }
    return t < length;
}
