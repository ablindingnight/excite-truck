// Prepares a terrain editor panel for each race, but players never see the panel. Race setup loads
// tedash.val, selects All Objects and saves the previous rule for panning at the edge of the screen.
// Ground setup registers eight counters for terrain, scenery and trees. A prebuilt swell map
// would skip this step, but no US track supplies one. The panel never displays the counts.
// Returning to the menus clears the counter list, releases the layout and restores the previous camera rule.
// Unused: the Wii game never opens this editor. The Objects page would let a designer choose
// a layer and adjust the density and size of scenery. Two paint pages would offer brushes for
// changing the ground surface or how much of the road shows. The Wii disc reader cannot list
// the brush files, so both pages would have no brushes. The Advanced page would offer to make
// a world map and a terrain model. Neither command could produce a file.
// Talks to: gameloop, blimpcam, gmat, tree, objplace, xlobj, lweight, roadopac, simpletga, ovlayout.
#include "game/objplace.h"
#include "game/terrpick.h"
#include "game/gmat.h"
#include "game/skagbag.h"

struct UMat;
#include "game/faninfo.h"
#include "game/cammgr.h"
#include "game/vidsetup.h"
#include <stdio.h>
#include "game/strcat.h"
#include "game/common.h"
#include "game/roadopac.h"
#include "game/lweight.h"
#include "game/mathutil.h"
#include "game/umat.h"
#include "game/ovlayout.h"
#include "game/eventq.h"
#include "game/layoutart.h"
#include "game/pathset.h"
#include "game/mrender.h"
#include "game/uidraw.h"
#include "game/simpletga.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/tedash.h"
#include "game/groundvis.h"
#include "game/heightfld.h"
#include "game/dbgdraw.h"
#include "game/model.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/buildquery.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/gart.h"
#include "game/plainvec.h"
#include <string.h>
#include <stddef.h>
#include <stdarg.h>
#include "game/strcopy.h"
#include "game/safedelete.h"

#include "game/simplearray.h"
#include "game/round.h"
#include "game/keycode.h"
#include "game/floatops.h"
#include "game/dashhelper.h"
#include "game/stub13.h"

struct Brush {
    // Unused: .tga file name without its extension; "-BAD" is added when the file gave no pixels.
    char name[0x20];  // offset 0x0
    // Unused: width in cells, each side capped at 16 when w * h is over 256; ApplyTerrainBrush skips 0.
    u32 w;            // offset 0x20
    // Unused: height in cells; capped as w is, and swapped with w when RotateCurrentBrush turns the brush.
    u32 h;            // offset 0x24
    // Unused: one level per cell, row by row (y * w + x), from BrushLevel; Sample blends them.
    u8 data[0x100];   // offset 0x28

    int Sample(u32 i, u32 j, u32 k) const;
};

struct Stat {
    // AddTedashStat fills it (gmat, objplace, tree, xlobj); only the terrain editor, never opened, draws it.
    char name[0x20];  // offset 0x0
    // The counter to show, such as gTreesDrawn; read only by the unopened terrain editor's stats.
    u32* value;       // offset 0x20
    // Stays 0: only the terrain editor's stats draw raises it to the largest value seen.
    u32 peak;         // offset 0x24
};

struct Cursor {
    // Unused: the latest cursor event scaled to 640x480; op 8 when none came. Nothing queues cursor events.
    CursorState s;        // offset 0x0
    // Unused: name of the text element last clicked; emptied once cursor flag 1 clears.
    char clicked[0x20];   // offset 0x14
    // Element under the cursor; set only in the terrain editor. The fly camera gate CanFlyCameraFromTedash never runs.
    char hover[0x20];     // offset 0x34
    // Unused: the cursor at the last click or drag step; a drag moves by s.x - prev.x.
    CursorState prev;     // offset 0x54
};

// A rate limiter on the wall clock: waits period seconds after each Reset (not timer.h's one-shot Timer).
struct Cooldown {
    // Sets the last time to -100 seconds and stores the supplied interval as the cooldown period.
    Cooldown(f32 interval) {
        last = -100.0f;
        period = interval;
    }
    static f32 Now(void);
    // Unused terrain dashboard timer. Tests whether the current time minus the interval is still before the last reset.
    int Waiting(void) { return Now() - period < last; }
    // Unused terrain dashboard timer. Restarts the interval by recording the current time in seconds.
    void Reset(void) { last = Now(); }
    // Unused: Now() in seconds at the last Reset; -100 so it starts out not waiting.
    f32 last;    // offset 0x0
    // Unused: seconds: kTeDashTwo for the two list timers, 5 for the brush rescan, 0.05 for painting.
    f32 period;  // offset 0x4
};

struct DashCmd {
    // Unused: the text element this command answers to; null leaves it to pred.
    const char* name;
    // Unused: else a test of the element's name.
    int (*pred)(const char* name);
    // Unused: called with the element's name for the first command that matches.
    void (*fn)(const char* name);
};

struct Cmd2 {
    // Unused: the clicked element this drag command answers to; null leaves it to pred.
    const char* name;
    // Unused: else a test of the clicked element's name.
    int (*pred)(const char* name);
    // Unused: gets the cursor's x move and the clicked name; nonzero moves the drag start (prev) to the cursor.
    int (*fn)(int d, const char* name);
};

// Unused terrain dashboard clock. Converts the millisecond counter to floating-point seconds.
inline f32 Cooldown::Now(void) { return GetMilliseconds() / 1000.0f; }

CamGate gTedashSavedFlyCamGate;
extern const f32 kTeDashTwo;
Cooldown gLayerListCooldown(kTeDashTwo);  // layer list
Cooldown gBrushListCooldown(kTeDashTwo);  // brush list
Cooldown gBrushRescanCooldown(5.0f);  // brush rescan
Cooldown gPaintCooldown(0.05f);  // paint rate
s32 gTedashLayer;  // current layer
s32 gTedashBrush;  // current brush
u8 gTedashShowPeaks;   // show peaks
u8 gTedashActive;
bool gTedashShowWorldMap;   // show world map
s32 gTedashWorldMapModel;
// Unused: the editor would cycle through Objects, Advanced, Material-Map and Road-Opacity.
// A separate digging tool has no page in this cycle.
enum TedashMode {
    kTedashObjects = 0,
    kTedashAdvanced = 1,
    kTedashMaterialMap = 2,
    kTedashRoadOpacity = 3
};
s32 gTedashMode;  // TedashMode
s32 gTedashMaterialIndex;  // world
s32 gTedashObjectLayer;  // object layer
s32 gTedashSelection;  // selected object
ILayout* gTedashLayout;
s16 gTedashDirtyRect[4];  // dirty rect
u8 gTedashPainting;
bool gDebugGroundLayerDraw;

FixedSimpleArray<Brush, 16> gTedashBrushes;
FixedSimpleArray<Stat, 32> gTedashStats;
Cursor gTedashCursor;

// Unused: would give the page button the current page's name, or an unknown label
// for a page outside the four-page cycle.
const char* GetTedashModeName(int mode) {
    const char* names[4] = {"Objects", "Advanced", "Material-Map", "Road-Opacity"};
    if (mode >= 0 && (u32)mode < 4) {
        return names[mode];
    }
    return "<unk>";
}

// Unused terrain dashboard lookup. Returns the material at the selected unsigned index modulo the material count.
UMat* GetTedashMaterial(void) { return GetUMat(gTedashMaterialIndex); }

// Unused: would copy the selected scenery item's settings from the current layer and report
// success. A selection outside the list would report failure and leave the previous details alone.
int GetTedashSelectedObject(ObjItem* out) {
    FixedSimpleArray<ObjItem, 16> list;
    ExtractTweakersFromLayer(&list, 0, GetTedashMaterial()->set_placer, gTedashObjectLayer);
    int ok = gTedashSelection >= 0 && gTedashSelection < list.count;
    if (ok) {
        *out = list[gTedashSelection];
    }
    return ok;
}

// Unused: Would cycle through available layers and All Objects, skipping missing layers.
void CycleTedashObjectLayer(int step) {
    do {
        gTedashObjectLayer = (gTedashObjectLayer + step + 7) % 7;
    } while (gTedashObjectLayer >= GetGroundObjectLayerCount(GetTedashMaterial()->set_placer) &&
             gTedashObjectLayer != 6);
}

// Unused objects command. Cycles forward through available object layers, stopping at layer 6 even if it has no data.
void TedashObjectsCommand(const char* name) { CycleTedashObjectLayer(1); }

// Unused terrain dashboard helper. Adds the step to the material index and leaves wrapping to the lookup.
void ChangeTedashMaterial(int step) { gTedashMaterialIndex += step; }

// Unused current-material command. Advances the terrain material index by one regardless of the item name.
void TedashCurMaterialCommand(const char* name) { ChangeTedashMaterial(1); }

// Unused: would switch the current layer between clustering scenery and shuffling its placement,
// then recalculate where the objects go.
void ToggleClumpFlag(const char* name) {
    bool* clump;
    ExtractTweakersFromLayer(0, (u8**)&clump, GetTedashMaterial()->set_placer, gTedashObjectLayer);
    *clump = !*clump;
    UpdateSetPlacer(GetTedashMaterial()->set_placer);
    ResolveSkagGrids(GetTedashMaterial()->set_placer);
}

// Parses an integer from text after "<prefix>:", returning the value on
// success or -1 if sscanf does not match.
int ParsePrefixedInteger(const char* prefix, const char* text) {
    char fmt[0x40];
    int parsed_index;
    SafeSprintf(fmt, 0x40, "%s:%%d", prefix);
    if (sscanf(text, fmt, &parsed_index) != 1) {
        parsed_index = -1;
    }
    return parsed_index;
}

// Unused terrain dashboard parser. Reads a signed decimal index after object: and returns -1 if conversion fails.
int ParseObjectIndex(const char* name) { return ParsePrefixedInteger("object", name); }

// Unused object item test. Accepts a parsed index other than -1 for selection or density dragging.
int IsObjectItemName(const char* name) { return ParseObjectIndex(name) != -1; }

// Unused: Would accept numbered layer choices except the water layer.
// An unreadable number or a value of minus one would also rule out the choice.
int IsOtherLayerItemName(const char* name) {
    int i = ParsePrefixedInteger("layer", name);
    int cur = GetWaterLayer();
    int r = 0;
    if (i != -1 && i != cur) {
        r = 1;
    }
    return r;
}

// A function nothing calls; the game keeps its constant 2.0f before the -100.0f below.
static f32 CellToWorld(f32 c) { return c * 2.0f; }

// Unused editor callback. Parses the layer index or stores -1 and sets the layer list's last time to -100.
void LoadLayerData(const char* name) {
    gTedashLayer = ParsePrefixedInteger("layer", name);
    gLayerListCooldown.last = -100.0f;
}

// Unused editor callback. Parses the brush index or stores -1 and sets the brush list's last time to -100.
void SelectTedashBrush(const char* name) {
    gTedashBrush = ParsePrefixedInteger("brush", name);
    gBrushListCooldown.last = -100.0f;
}

// Unused brush item test. Recognizes a brush: number other than -1 for hovering or selecting a brush.
int IsBrushItemName(const char* name) { return ParsePrefixedInteger("brush", name) != -1; }

// Unused object selection command. Stores the index parsed from the clicked name for later edits.
void SelectTedashObject(const char* name) { gTedashSelection = ParseObjectIndex(name); }

// Unused: would advance to the next of four pages, clear the brush list and let the next
// brush search start without waiting five seconds.
void NextTedashMode(const char* s) {
    gBrushRescanCooldown.last = -100.0f;
    gTedashMode = (gTedashMode + 1) % 4;
    gTedashBrushes.count = 0;
}

// Unused: if the terrain model file opened, the editor would request the first racing line
// up to ten times, stopping if the line was missing. The Wii writer would add no racing line data.
void SaveRacingLines(int fd) {
    MemAllowWhenDisabled();
    for (int i = 0; i < 10; i++) {
        void* obj = GetRacingLines()->GetRacingLine(0);
        if (!obj) {
            break;
        }
        WriteRacingLine(fd, obj);
    }
    MemForbidWhenDisabled();
}

// Unused terrain conversion. Multiplies a grid coordinate by the cell size, which both callers set to 2.
static inline f32 GridToWorld(int v, f32 cell) { return v * cell; }

// Unused: the editor would try to export the terrain as worldmodel.mml. The Wii game cannot
// create that file, so the export would stop before writing anything. With a writable file the
// editor would sample heights every 16 m over a square extending 1024 m each way from the centre.
// Each grid square would become two triangles covered with worldmap.tex.
void SaveWorldModelFile(const char* name) {
    int fd = CreateFileFromName("worldmodel.mml");
    if (fd == -1) {
        return;
    }
    FilePrintf(fd, "surf\r\n");
    FilePrintf(fd, "\ttex worldmap.tex\r\n");
    FilePrintf(fd, "\ttype normal\r\n");
    int n = 0;
    for (int x = -0x200; x <= 0x200; x += 8) {
        for (int z = -0x200; z <= 0x200; z += 8) {
            ValVec3 nrm;
            f32 fx = GridToWorld(x, 2.0f);
            f32 fz = GridToWorld(z, 2.0f);
            f32 h = GetHeightfieldHeight(&nrm, fx, fz);
            f32 u = (x + 0x200) / 1024.0f;
            f32 v = (z + 0x200) / 1024.0f;
            FilePrintf(fd, "\tpt %.2f,%.2f,%.2f\r\n", fx, h, fz);
            FilePrintf(fd, "\tuv %.3f, %.3f\r\n", u, v);
            FilePrintf(fd, "\tn %.3f, %.3f, %.3f\r\n", nrm.x, nrm.y, nrm.z);
            if (x > -0x200 && z > -0x200) {
                FilePrintf(fd, "\ttri %d, %d, %d\r\n", n, n - 1, n - 0x81);
                FilePrintf(fd, "\ttri %d, %d, %d\r\n", n - 0x81, n - 1, n - 0x82);
            }
            n++;
        }
    }
    FilePrintf(fd, "end\r\n");
    SaveRacingLines(fd);
    FilePrintf(fd, "end\r\n");
    FileClose(&fd);
}

// Unused: Generate World Map would look up the current material but produce no map.
void TedashGenerateWmap(const char* name) {
    GetUMat(gTedashMaterialIndex);
    MemAllowWhenDisabled();
    MemForbidWhenDisabled();
}

// Unused: Save would request two ground material images or one road opacity image on the paint pages.
// The Wii game cannot create the material files at those paths and has no editable road image to save.
// The other pages have nothing to save here.
void TedashSaveMatmap(const char* name) {
    switch (gTedashMode) {
    case kTedashMaterialMap:
        SaveMaterialMapTgas();
        break;
    case kTedashRoadOpacity:
        SaveRoadOpacityTga();
        break;
    }
}

// Unused layer menu hover handler. Restarts the two-second interval for showing the layer list.
void OpenLayerDropdown(const char* name) { gLayerListCooldown.Reset(); }

// Unused brush menu hover handler. Restarts the two-second interval for showing the brush list.
void OpenBrushDropdown(const char* name) { gBrushListCooldown.Reset(); }

// Unused terrain dashboard label test. Selects Objects On for layer 7 and Objects Off for every other value.
int AreTedashObjectsOn(void) { return gTedashObjectLayer == 7; }

// Unused object toggle. Changes layer 7 to 6 and any other layer to 7.
void ToggleTedashObjects(const char* name) { gTedashObjectLayer = gTedashObjectLayer == 7 ? 6 : 7; }

static DashCmd gTedashHoverCommands[4] = {
    {"layer_dropdown", 0, OpenLayerDropdown},
    {0, IsOtherLayerItemName, OpenLayerDropdown},
    {"brush_dropdown", 0, OpenBrushDropdown},
    {0, IsBrushItemName, OpenBrushDropdown},
};

// Unused: resting the cursor on the Layers or Brushes heading or an eligible list item
// would restart the two-second wait before that list closes. The water layer would not count.
void RunTedashCommand(TextElem* text_elem) {
    const DashCmd* command = gTedashHoverCommands;
    for (u32 i = 0; i < 4; i++, command++) {
        if ((command->name && strcmp(command->name, text_elem->name) == 0) ||
            (command->pred && command->pred(text_elem->name))) {
            gTedashHoverCommands[i].fn(text_elem->name);
            break;
        }
    }
}

static DashCmd gTedashCommands[11] = {
    {"cur_material", 0, TedashCurMaterialCommand},
    {"objects", 0, TedashObjectsCommand},
    {"object_clump", 0, ToggleClumpFlag},
    {"mode_button", 0, NextTedashMode},
    {"generate_wmap", 0, TedashGenerateWmap},
    {"save_matmap", 0, TedashSaveMatmap},
    {"toggle_objects", 0, ToggleTedashObjects},
    {"dump_world_model", 0, SaveWorldModelFile},
    {0, IsObjectItemName, SelectTedashObject},
    {0, IsOtherLayerItemName, LoadLayerData},
    {0, IsBrushItemName, SelectTedashBrush},
};

// Unused: Would run the first command matching the clicked label or numbered list item.
void ProcessCommandElement(TextElem* text_elem) {
    const DashCmd* command = gTedashCommands;
    for (u32 i = 0; i < 11; i++, command++) {
        if ((command->name && strcmp(command->name, text_elem->name) == 0) ||
            (command->pred && command->pred(text_elem->name))) {
            gTedashCommands[i].fn(text_elem->name);
            break;
        }
    }
}

// Unused: Would check the cursor against the label's size and alignment. The left and top edges
// would count as inside, the right and bottom edges as outside.
int CheckTextElementHover(const TextElem* text_elem, const char* text) {
    f32 w = CalculateDashTextWidth(text, text_elem->scale);
    f32 h = GetDashTextHeight(text_elem->scale);
    u32 just = text_elem->just;
    f32 off;
    f32 x = text_elem->pos.x;
    f32 right = x + w;
    if (just & 1) {
        off = 0.0f;
    } else if (just & 2) {
        off = -w;
    } else {
        off = -w / 2.0f;
    }
    return gTedashCursor.s.x >= x + off && gTedashCursor.s.x < right + off &&
           gTedashCursor.s.y >= text_elem->pos.y && gTedashCursor.s.y < text_elem->pos.y + h;
}

// Unused: labels would start grey. The first label under the cursor would turn white and
// run its command for pointing, such as opening a list. Pressing there would run the label's
// click command and set the starting point for dragging. While held, the clicked label would
// turn yellow and keep other labels from responding.
void DrawTedashText(TextElem* text_elem, const char* fmt, ...) {
    char buf[0x100];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    text_elem->color = 0xFFD8D8D8;
    Cursor* cursor = &gTedashCursor;
    if (cursor->clicked[0]) {
        if (strcasecmp(cursor->clicked, text_elem->name) == 0) {
            text_elem->color = 0xFFFFFF00;
        }
    } else if (cursor->hover[0]) {
        if (strcasecmp(cursor->hover, text_elem->name) == 0) {
            text_elem->color = 0xFFFFFFFF;
        }
    } else if (CheckTextElementHover(text_elem, buf)) {
        SafeStrCopy(cursor->hover, text_elem->name, sizeof(cursor->hover));
        text_elem->color = 0xFFFFFFFF;
        RunTedashCommand(text_elem);
        if (gTedashCursor.s.op == 0) {
            ProcessCommandElement(text_elem);
            SafeStrCopy(gTedashCursor.clicked, text_elem->name, sizeof(gTedashCursor.clicked));
            gTedashCursor.prev = gTedashCursor.s;
        }
    }
    DrawTextElementf(text_elem, "%s", buf);
}

// Unused editor display. Draws the Material label and current material name in cur_material.
void UpdateTedashMaterialText(void) {
    UMat* w = GetTedashMaterial();
    DrawTedashText(gTedashLayout->Find("cur_material"), "Material: %s", w->name);
}

// Unused editor helper. Finds the named layout art and draws its box in the element's own color.
void DrawTedashBox(const char* name) {
    GartElem* b = gTedashLayout->FindGart(name);
    b->DrawBox(b->color);
}

// Unused: Would draw one row per registered counter and keep track of the highest reading.
// The editor would show the current reading. Nothing switches the display to peak values.
void DrawTedashStats(void) {
    Stat* stat;
    DrawTedashBox("stats_box");
    TextElem* num = gTedashLayout->Find("stats_colnumber");
    TextElem* name = gTedashLayout->Find("stats_colname");
    f32 row = (gTedashLayout->FindGart("stats_col"))->h;
    for (int i = 0; i < gTedashStats.count; i++) {
        stat = gTedashStats.At(i);
        if (stat->peak < *stat->value) {
            stat->peak = *stat->value;
        }
        TextElem t = *num;
        t.pos.y += row * i;
        DrawTextElementf(&t, "%d", gTedashShowPeaks ? stat->peak : *stat->value);
        TextElem t2 = *name;
        t2.pos.y += row * i;
        DrawTextElementf(&t2, "%s", stat);
    }
}

// Unused advanced page. Draws the Generate World Map and Generate World Model labels only.
void UpdateAdvancedPage(void) {
    DrawTedashText(gTedashLayout->Find("generate_wmap"), "Generate World Map");
    DrawTedashText(gTedashLayout->Find("dump_world_model"), "Generate World Model");
}

// Unused: Would look in separate folders for ground and road brushes.
// The excavation folder has no matching page in the editor.
const char* GetBrushPath(int mode) {
    switch (mode) {
    case 2:
        return "brush\\";
    case 3:
        return "roadbrush\\";
    case 5:
        return "excavate\\";
    }
    return "";
}

// Unused: would read the image from the bottom row up and take the strongest of the four
// colour and opacity channels as the brush strength at each point.
static inline u32 BrushLevel(SimpleTGA* img, u32 x, u32 y) {
    u32 row = img->height - 1 - y;
    u32 px = img->pixels[row * img->width + x];
    u32 m = (px >> 8) & 0xFF;
    u32 c0 = px & 0xFF;
    if (c0 > m) {
        m = c0;
    }
    u32 c2 = (px >> 16) & 0xFF;
    if (c2 > m) {
        m = c2;
    }
    u32 c3 = px >> 24;
    if (c3 > m) {
        m = c3;
    }
    return m;
}

// Unused: would load up to 16 brushes and mark a brush with zero width as bad.
// Only if an image contained more than 256 pixels in total would the editor trim it to at most
// 16 rows and 16 columns.
static inline void LoadBrushFiles(char* name, char* path, const char* dir, int find_handle) {
    do {
        Brush* brush = gTedashBrushes.Add();
        SafeStrCopy(brush->name, name, 0x20);
        if (strchr(brush->name, '.')) {
            *strchr(brush->name, '.') = 0;
        }
        brush->h = 0;
        brush->w = 0;
        {
            HeapGuard guard;
            SafeSprintf(path, 0x40, "%s%s", dir, name);
            SimpleTGA* img = LoadTextureImage(path);
            if (img) {
                brush->w = img->width;
                brush->h = img->height;
                if (brush->w * brush->h > 0x100) {
                    brush->w = brush->w > 16 ? 16 : brush->w;
                    brush->h = brush->h > 16 ? 16 : brush->h;
                }
                for (u32 x = 0; x < brush->w; x++) {
                    for (u32 y = 0; y < brush->h; y++) {
                        brush->data[y * brush->w + x] = BrushLevel(img, x, y);
                    }
                }
                FreeSimpleTGA(img);
            }
        }
        if (brush->w == 0) {
            StrNCat(brush->name, "-BAD", 0x20);
        }
        if (gTedashBrushes.count + 1 > gTedashBrushes.cap) {
            break;
        }
    } while (FileFindNext(find_handle, name, 0x20));
    FileFindClose(find_handle);
}

// Unused: while the brush list was open, the editor would clear it and search the current
// page's folder for TGA images at most once every five seconds. Changing pages would allow an
// earlier search. The Wii disc reader cannot list files in a folder, so the list would stay empty.
void RescanBrushes(void) {
    char name[0x20];
    char pat[0x40];
    char path[0x40];
    if (gBrushRescanCooldown.Waiting()) {
        return;
    }
    gBrushRescanCooldown.Reset();
    gTedashBrushes.count = 0;
    const char* dir = GetBrushPath(gTedashMode);
    SafeSprintf(pat, 0x40, "%s*.tga", dir);
    u32 h = FindFirstFile(pat, name, 0x20);
    if (h == -1) {
        return;
    }
    LoadBrushFiles(name, path, dir, h);
}

// Unused brush bounds check. Rejects coordinates below -512 or above 512 on either axis.
int IsOutsideTerrainGrid(int x, int z) { return x < -0x200 || x > 0x200 || z < -0x200 || z > 0x200; }

// Unused: would space samples two grid units apart for ground materials and four for road
// opacity. Each grid unit is two metres. The unavailable digging tool would use one grid unit.
int GetBrushGridSpacing(void) {
    switch (gTedashMode) {
    case kTedashMaterialMap:
        return 2;
    case kTedashRoadOpacity:
        return 4;
    case 5:
        return 1;
    }
    return 0;
}

// Unused brush helper. The cell loop offsets both axes by the index minus half the span, rounded down, in grid steps.
s16 GetBrushGridX(s16 base, int i, u32 n) { return base + (i - n / 2) * (s16)GetBrushGridSpacing(); }

// Unused excavation bounds helper. Centers the Z offset in grid steps for mode 5, outside the dashboard's 0-3 cycle.
s16 GetBrushGridZ(s16 base, int i, u32 n) { return base + (i - n / 2) * (s16)GetBrushGridSpacing(); }

s32 gTedashBrushScale = 1;  // brush scale (.sdata: defined after the brush-list strings)

// Unused: Would read one brush strength per cell. Enlarging a brush would blend nearby values,
// but the editor keeps the brush at its original size.
inline int Brush::Sample(u32 i, u32 j, u32 k) const {
    u32 bi = i / k;
    u32 bj = j / k;
    u32 ri = i % k;
    u32 rj = j % k;
    if (!(ri == 0 && rj == 0)) {
        u32 i1 = bi + 1 < w - 1 ? bi + 1 : w - 1;
        u32 j1 = bj + 1 < h - 1 ? bj + 1 : h - 1;
        f32 tx = (f32)ri / (f32)k;
        u8 a = data[bj * w + bi];
        u8 c = data[bj * w + i1];
        u8 d = data[j1 * w + bi];
        f32 top = Lerp(a, c, tx);
        u8 e = data[j1 * w + i1];
        f32 bot = Lerp(d, e, tx);
        f32 ty = (f32)rj / (f32)k;
        return (int)(Lerp(top, bot, ty));
    }
    return data[bj * w + bi];
}

// Unused: Would line up a brush with the ground grid, then paint or preview each cell inside
// the terrain bounds at its original strength. A brush with no width would do nothing.
// The extra digging steps belong to a page the editor cannot select.
void ApplyTerrainBrush(ValVec3* pos, Brush* b, void (*cb)(s16, s16, int)) {
    if (b->w == 0) {
        return;
    }
    u32 height;
    s16 signedZ;
    int maskZ;
    f32 spacing;
    f32 coordinateX = pos->x;
    spacing = 2.0f;
    s16 cx = (s16)Round(coordinateX / spacing) & ~(GetBrushGridSpacing() - 1);
    f32 coordinateZ = pos->z;
    spacing = 2.0f;
    int roundedZ = Round(coordinateZ / spacing);
    maskZ = GetBrushGridSpacing() - 1;
    signedZ = (s16)roundedZ;
    s16 cz;
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        const s32 scale = gTedashBrushScale;
        u32 width = b->w;
        height = b->h;
        u32 nw = scale * width;
        // A second build-kind test (see game/buildquery.h).
        BuildKind brush = BuildMode();
        if (brush == kBuildRetail) {
            int mode = gTedashMode;
            // Compute scaled terrain brush height and snap cursor Z to grid stride.
            u32 nh = scale * height;
            int alignedZ = signedZ & ~maskZ;
            cz = (s16)alignedZ;
            if (mode == 5) {
                V2C a(2.0f * GetBrushGridX(cx, 0, nw), 2.0f * GetBrushGridZ(cz, 0, nh));
                V2C c(2.0f * GetBrushGridX(cx, nw - 1, nw), 2.0f * GetBrushGridZ(cz, nh - 1, nh));
                TerrainExcavateBegin(&a, &c);
            }
            for (u32 i = 0; i < nw; i++) {
                for (u32 j = 0; j < nh; j++) {
                    s16 gx = GetBrushGridX(cx, i, nw);
                    s16 gz = GetBrushGridX(cz, j, nh);
                    if (IsOutsideTerrainGrid(gx, gz)) {
                        continue;
                    }
                    u32 k = gTedashBrushScale;
                    cb(gx, gz, (u8)b->Sample(i, j, k));
                }
            }
            if (gTedashMode == 5) {
                TerrainExcavateEnd();
            }
        }
    }
}

// Centre of cell c in world units.
static inline f32 CellCentre(int c, f32 scale) { return kTeDashTwo + c * scale; }

// Unused: would mark a brush cell with a vertical line starting half a metre above the ground.
// Its width would match the spacing between samples. Zero strength would leave a faint black line.
void DrawBrushCellLine(int x, int z, int alpha, u32 color, f32 h) {
    ValVec3 p;
    p.x = CellCentre(x, 2.0f);
    p.y = 0.0f;
    p.z = CellCentre(z, 2.0f);
    p.y = 0.5f + GetHeightfieldHeight(0, p.x, p.z);
    ValVec3 q = p;
    p.y += h;
    f32 w = kTeDashTwo * (s16)GetBrushGridSpacing();
    if (alpha == 0) {
        color = 0xFF000000;
        alpha = 0x20;
    }
    DrawLineSegment(&p, &q, (color & 0xFFFFFF) | (alpha << 24), w);
}

// The cell center offset and line width share this value. The cell spacing uses a separate 2.0f.
const f32 kTeDashTwo = 2.0f;

// Unused brush preview. Draws a white vertical line 0.2 units high, or a faint black line for zero alpha.
void DrawBrushCell(s16 x, s16 z, int alpha) { DrawBrushCellLine(x, z, alpha, 0xFFFFFFFF, 0.2f); }

// Unused: After painting ground materials, would recalculate the terrain squares touching
// the painted area at five levels of detail. Road opacity changes would skip this step.
void RefreshPaintedFanCells(void) {
    if (gTedashMode != kTedashMaterialMap) {
        return;
    }
    for (s16 s = 4; s <= 0x40; s *= 2) {
        for (s16 x = s - 0x200; x < 0x200; x += s * 2) {
            for (s16 z = s - 0x200; z < 0x200; z += s * 2) {
                if (x - s <= gTedashDirtyRect[1] && x + s >= gTedashDirtyRect[0] && z - s <= gTedashDirtyRect[3] &&
                    z + s >= gTedashDirtyRect[2]) {
                    ComputeFanCellMaterial(x, z, s);
                }
            }
        }
    }
}

// Unused: on the material page, a nonzero brush strength would blend a cell towards the chosen
// surface while reserving the water share. The editor would reject the water layer, cells outside
// the material map and cells with at least 128 parts water out of 255. A red line would mark
// each rejected cell. Accepted cells would define the area to refresh.
// Road painting would need an editable image the game never creates. Digging has no editor page.
void PaintBrushCell(s16 x, s16 z, int brush_weight) {
    switch (gTedashMode) {
    case kTedashMaterialMap:
        if (brush_weight) {
            if (PaintLayerWeight(x, z, gTedashLayer, 0xFF, (u32)brush_weight / 255.0f)) {
                gTedashDirtyRect[0] = gTedashDirtyRect[0] < x ? gTedashDirtyRect[0] : x;
                gTedashDirtyRect[1] = gTedashDirtyRect[1] > x ? gTedashDirtyRect[1] : x;
                gTedashDirtyRect[2] = gTedashDirtyRect[2] < z ? gTedashDirtyRect[2] : z;
                gTedashDirtyRect[3] = gTedashDirtyRect[3] > z ? gTedashDirtyRect[3] : z;
            } else {
                DrawBrushCellLine(x, z, brush_weight, 0xFFFF0000, 3.0f);
            }
        }
        break;
    case kTedashRoadOpacity:
        SetRoadOpacityPixel(x, z, brush_weight);
        break;
    case 5: {
        f32 fx = GridToWorld(x, 2.0f);
        f32 fz = GridToWorld(z, 2.0f);
        TerrainExcavateCell(brush_weight, fx, fz);
        break;
    }
    }
}

// Resets the cooldown and allows painting only when the wait is over.
int TryStartPaint(const ValVec3* hit) {
    int r = 0;
    if (!gPaintCooldown.Waiting()) {
        gPaintCooldown.Reset();
        r = 1;
    }
    return r;
}

// Unused: the Wii brush list stays empty, so the editor would stop before aiming. With a brush
// selected, the editor would aim at the ground unless the cursor was over a label on the previous draw.
// A press over the ground would begin a stroke. Holding it would paint at most once every 0.05 seconds.
// Between strokes the editor could show a preview of the brush.
void UpdateTerrainPainting(void) {
    u8 was = gTedashPainting;
    gTedashPainting = 0;
    if (gTedashCursor.hover[0] == 0 && gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
        ValVec3 hit;
        if (PickTerrainAtScreen(&hit, 0, 0, GetCameraMatrix(), gTedashCursor.s.x, gTedashCursor.s.y)) {
            if ((gTedashCursor.s.flags & 1) && (gTedashCursor.s.op == 0 || was)) {
                gTedashPainting = 1;
                if (TryStartPaint(&hit)) {
                    gTedashDirtyRect[0] = 0x400;
                    gTedashDirtyRect[2] = 0x400;
                    gTedashDirtyRect[3] = -0x400;
                    gTedashDirtyRect[1] = -0x400;
                    ApplyTerrainBrush(&hit, &gTedashBrushes[gTedashBrush], PaintBrushCell);
                    RefreshPaintedFanCells();
                }
            } else if (!(gTedashCursor.s.flags & 2)) {
                ApplyTerrainBrush(&hit, &gTedashBrushes[gTedashBrush], DrawBrushCell);
            }
        }
    }
}

// Unused Tedash drawing code. Shows the save label and selects Objects On only for layer 7.
void DrawTedashPaintTexts(const char* label) {
    DrawTedashText(gTedashLayout->Find("save_matmap"), label);
    const char* t = AreTedashObjectsOn() ? "Objects On" : "Objects Off";
    DrawTedashText(gTedashLayout->Find("toggle_objects"), t);
}

// The game copies these two position words as bits; the helper and its spelling are guesses.
static inline void CopyBrushPosition(V2* dst, const V2* src) {
#if defined(__MWERKS__)
    u32* d = (u32*)dst;
    const u32* s = (const u32*)src;
    u32 x = *s++;
    u32 y = *s;
    *d++ = x;
    *d = y;
#else
    memcpy(dst, src, sizeof(*dst));
#endif
}

// Unused: would show the current brush or open the list for two seconds after pointing at Brushes.
// Selecting a brush would close the list early. The Wii disc reader cannot list brush files,
// so the open list would say "No Brushes".
void UpdateBrushSelector(void) {
    f32 row = (gTedashLayout->FindGart("matmap_col"))->h;
    const TextElem* src = gTedashLayout->Find("brush_col");
    TextElem t;
    t.name = src->name;
    CopyBrushPosition(&t.pos, &src->pos);
    t.elemJust = src->elemJust;
    t.scale = src->scale;
    t.just = src->just;
    t.color = src->color;
    t.defText = src->defText;
    char item_name[0x20];
    DrawTedashText(gTedashLayout->Find("brush_dropdown"), "Brushes");
    if (gBrushListCooldown.Waiting()) {
        RescanBrushes();
        if (gTedashBrushes.count > 0) {
            for (int i = 0; i < gTedashBrushes.count; i++) {
                SafeSprintf(item_name, 0x20, "brush:%d", i);
                t.name = item_name;
                DrawTedashText(&t, "%s", &gTedashBrushes[i]);
                t.pos.y += row;
            }
        } else {
            DrawTextElementf(&t, "No Brushes");
        }
    } else {
        const char* brush_name = "<no brush>";
        if (gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
            brush_name = gTedashBrushes[gTedashBrush].name;
        }
        DrawTextElementf(&t, "%s", brush_name);
    }
}

// Unused: would show the selected ground layer. Pointing at Layers would open the list for
// two seconds, showing the layer names or "No Layers" for an empty list. Choosing a layer would
// close the list early. The water layer could appear but could not be selected.
void PopulateLayerDropdown(void) {
    f32 row = (gTedashLayout->FindGart("matmap_col"))->h;
    DrawTedashText(gTedashLayout->Find("layer_dropdown"), "Layers");
    TextElem t = *gTedashLayout->Find("layer_col");
    char item_name[0x20];
    if (gLayerListCooldown.Waiting()) {
        GMat* layers = GetTedashMaterial()->material;
        if (GetLayerCount(layers) > 0) {
            for (int i = 0; i < GetLayerCount(layers); i++) {
                SafeSprintf(item_name, 0x20, "layer:%d", i);
                t.name = item_name;
                DrawTedashText(&t, "%s", GetGMatLayerName(layers, i));
                t.pos.y += row;
            }
        } else {
            DrawTextElementf(&t, "No Layers");
        }
    } else {
        DrawTextElementf(&t, "%s", GetGMatLayerName(GetTedashMaterial()->material, gTedashLayer));
    }
}

// Unused editor page. Draws paint controls with the Save Road-Opacity Map label, then updates the brush selector.
void UpdateRoadOpacityPage(void) {
    DrawTedashPaintTexts("Save Road-Opacity Map");
    UpdateBrushSelector();
}

// Unused Tedash page. Draws the save and object labels, updates the brush selector and draws the layer dropdown.
void UpdateMaterialMapPage(void) {
    DrawTedashPaintTexts("Save Material Maps");
    UpdateBrushSelector();
    PopulateLayerDropdown();
}

// Unused: The Objects page would start at All Objects with no item details. Choosing a layer
// would show its number starting at one, whether objects cluster together, and a name and
// density for each item. Selecting an item would reveal its minimum and maximum size.
void UpdateObjectStatistics(void) {
    if (gTedashObjectLayer == 6) {
        DrawTedashText(gTedashLayout->Find("objects"), "All Objects");
        return;
    }
    UMat* world = GetTedashMaterial();
    FixedSimpleArray<ObjItem, 16> list;
    u8* clump = 0;
    ExtractTweakersFromLayer(&list, &clump, world->set_placer, gTedashObjectLayer);
    const char* clump_name = "Dispersed";
    if (*clump) {
        clump_name = "Clumpy";
    }
    DrawTedashText(gTedashLayout->Find("object_clump"), "%s", clump_name);
    TextElem num = *gTedashLayout->Find("objcolnumber");
    TextElem name = *gTedashLayout->Find("objcolname");
    f32 row = (gTedashLayout->FindGart("stats_col"))->h;
    char item_name[0x20];
    for (int i = 0; i < list.count; i++) {
        ObjItem* it = &list.data[i];
        SafeSprintf(item_name, 0x20, "object:%d", i);
        TextElem t = num;
        t.name = item_name;
        t.pos.y += row * i;
        DrawTedashText(&t, "%d", *it->density);
        TextElem t2 = name;
        t2.name = item_name;
        t2.pos.y += row * i;
        DrawTedashText(&t2, "%s", it->name);
    }
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        DrawTedashBox("object_box");
        DrawTextElemDefault(gTedashLayout->Find("scale_title"));
        DrawLayoutTextF(gTedashLayout, "obj_name", "%s", it.name);
        DrawTedashText(gTedashLayout->Find("obj_scale_min"), "%.2f", it.scale->min);
        DrawTedashText(gTedashLayout->Find("obj_scale_max"), "%.2f", it.scale->max);
    }
    DrawTedashText(gTedashLayout->Find("objects"), "Object layer: %d", gTedashObjectLayer + 1);
}

// Unused: Dragging a scenery item sideways would change density by one step per two cursor units,
// between 0 and 128. A change would make the game recalculate placement.
int AdjustItemDensity(int drag_delta, const char* name) {
    int changed = 0;
    int idx = ParseObjectIndex(name);
    UMat* world = GetTedashMaterial();
    FixedSimpleArray<ObjItem, 16> list;
    ExtractTweakersFromLayer(&list, 0, world->set_placer, gTedashObjectLayer);
    int v;
    s32* density = list[idx].density;
    v = *density + drag_delta / 2;
    int c = MaxI(v, 0);
    if (*density != MinI(c, 0x80)) {
        c = MaxI(v, 0);
        *density = MinI(c, 0x80);
        UpdateSetPlacer(world->set_placer);
        ResolveSkagGrids(world->set_placer);
        changed = 1;
    }
    return changed;
}

// Unused object scale adjustment. Converts each unit of horizontal drag into a signed scale change of 0.05.
f32 get_object_scale_delta(int drag_delta) { return 0.05f * drag_delta; }

// Unused: dragging right would raise the minimum size by 0.05 times normal size per cursor unit.
// Dragging left would lower it at the same rate. The limits are 0.05 times normal size and the
// current maximum. A change would prompt fresh random sizes and angles when drawing the objects.
int AdjustObjScaleMin(int drag_delta, const char* s) {
    ObjScale* scale_range;
    int changed;
    f32 v;
    f32 n;
    changed = 0;
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        scale_range = it.scale;
        v = scale_range->max;
        n = scale_range->min + get_object_scale_delta(drag_delta);
        v = MinF(v, n);
        v = MaxF(v, 0.05f);
        if (v != scale_range->min) {
            scale_range->min = v;
            it.scale->dirty = 1;
            changed = 1;
        }
    }
    return changed;
}

// Unused: dragging right would raise the maximum size by 0.05 times normal size per cursor unit.
// Dragging left would lower it at the same rate. The limits are the current minimum and ten times
// normal size. A change would prompt fresh random sizes and angles when drawing the objects.
int AdjustObjScaleMax(int drag_delta, const char* s) {
    ObjScale* scale_range;
    f32 lo;
    int changed = 0;
    f32 v = 10.0f;
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        scale_range = it.scale;
        lo = scale_range->min;
        f32 n = scale_range->max + get_object_scale_delta(drag_delta);
        v = MinF(v, n);
        v = MaxF(v, lo);
        if (v != scale_range->max) {
            scale_range->max = v;
            it.scale->dirty = 1;
            changed = 1;
        }
    }
    return changed;
}

static Cmd2 gTedashDragCommands[3] = {
    {0, IsObjectItemName, AdjustItemDensity},
    {"obj_scale_min", 0, AdjustObjScaleMin},
    {"obj_scale_max", 0, AdjustObjScaleMax},
};

// Unused: Would use sideways movement to adjust density or a size limit on the clicked item.
// Only an actual change would move the starting point for the next adjustment.
void HandleTedashDrag(void) {
    if (!gTedashCursor.clicked[0]) {
        return;
    }
    int drag_delta = gTedashCursor.s.x - gTedashCursor.prev.x;
    if (!drag_delta) {
        return;
    }
    const Cmd2* command = gTedashDragCommands;
    for (u32 i = 0; i < 3; i++, command++) {
        if ((command->name && strcmp(command->name, gTedashCursor.clicked) == 0) ||
            (command->pred && command->pred(gTedashCursor.clicked))) {
            if (gTedashDragCommands[i].fn(drag_delta, gTedashCursor.clicked)) {
                gTedashCursor.prev = gTedashCursor.s;
            }
            break;
        }
    }
}

// Unused cursor conversion. Rescales screen coordinates in place to 640 by 480. The event queue stays empty.
void ScaleCursorTo640x480(CursorState* cursor) {
    cursor->x = cursor->x * 640 / gScreenWidth;
    cursor->y = cursor->y * 480 / gScreenHeight;
}

// Unused: Would copy the brush pixels into their new positions after a quarter turn.
static inline void RotateBrushSized(Brush* brush, const Brush& tmp, int op, u32 h, u32 w) {
    char* destination;
    int x;
    int y;
    u32 r;
    u32 l;
    int next;
    const u8* pixels = tmp.data;
    for (x = 0, next = 1; x < brush->w; x++, next++) {
        u32 rowLast = h - x - 1;
        l = rowLast * w;
        destination = &brush->name[x];  // column x, counted from the brush's first byte
        r = w * next - 1;
        for (y = 0; y < brush->h; y++) {
            if (op == 6) {
                destination[offsetof(Brush, data) + y * brush->w] = pixels[(int)(r - y)];
            } else {
                const u8* const sourceBytes = tmp.data;
                destination[offsetof(Brush, data) + y * brush->w] = sourceBytes[(int)(y + l)];
            }
        }
    }
}

// Unused: Would turn the selected brush a quarter turn in either direction, swapping width and height.
void RotateCurrentBrush(int op) {
    if ((u32)(op - 6) > 1) {
        return;
    }
    if (gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
        Brush* brush = &gTedashBrushes[gTedashBrush];
        Brush tmp = *brush;
        u32 w;
        u32 h;
        h = tmp.h;
        brush->w = h;
        w = tmp.w;
        brush->h = w;
        RotateBrushSized(brush, tmp, op, h, w);
    }
}

// Unused: new pointer input would move the cursor on the 640 by 480 page and let the editor
// check for a drag or a quarter turn of the brush.
void UpdateTedashCursor(CursorState* cursor) {
    gTedashCursor.s.op = 8;
    if (cursor) {
        gTedashCursor.s = *cursor;
        ScaleCursorTo640x480(&gTedashCursor.s);
        HandleTedashDrag();
        RotateCurrentBrush(gTedashCursor.s.op);
    }
}

// Unused: Would check for cursor input outside layout editing. The Wii game never queues any.
void PollTedashCursor(void) {
    if (gTedashLayout->IsEditing() == 0) {
        CursorState cursor;
        if (PollQueuedEvent(&cursor)) {
            UpdateTedashCursor(&cursor);
        } else {
            UpdateTedashCursor(0);
        }
    }
}

// Unused: before drawing labels again, the editor would forget which label the cursor was over.
// On paint pages this would happen after checking for a stroke. A release would end dragging.
void ClearTedashHover(void) {
    gTedashCursor.hover[0] = 0;
    if (gTedashCursor.clicked[0] && !(gTedashCursor.s.flags & 1)) {
        gTedashCursor.clicked[0] = 0;
    }
}

// Unused: pointing at a label would prevent the flying camera from panning at the screen edge.
// Race setup installs this rule, but no Wii button selects that camera control.
int CanFlyCameraFromTedash(s32, s32) { return gTedashCursor.hover[0] == 0; }

// Loads the editor layout at race setup, selects All Objects and empties the brush list.
// Saves the previous camera panning rule so leaving the game loop can restore it.
void LoadTedashValues(void) {
    gTedashLayout = LoadOverlayLayout("tedash.val");
    gTedashObjectLayer = 6;
    gTedashBrushes.count = 0;
    gTedashSavedFlyCamGate = SetFlyCamGate(CanFlyCameraFromTedash);
    gTedashWorldMapModel = -1;
}

// Restores the previous camera rule, releases the editor layout and clears the counter list
// when the game loop ends. No world map model was loaded here.
void FreeTedash(void) {
    SetFlyCamGate(gTedashSavedFlyCamGate);
    SafeDelete(gTedashLayout);
    if (gTedashWorldMapModel != -1) {
        mrModelUnload(gTedashWorldMapModel);
        gTedashWorldMapModel = -1;
    }
    gTedashStats.count = 0;
}

// Unused: with the panel layout loaded, the editor would check the cursor and select the current
// ground material. It would ask to show scenery from the chosen layer. The Advanced page and
// All Objects would skip that request.
void UpdateTedash(void) {
    if (gTedashLayout) {
        PollTedashCursor();
        SetCurrentGroundSet(GetUMat(gTedashMaterialIndex));
        if (gTedashMode != kTedashAdvanced && gTedashObjectLayer != 6) {
            SetSkagOwnerFilter(gTedashObjectLayer);
        }
    }
}

// Unused: would draw the terrain panel. The paint pages would check for a brush stroke.
// Objects and Advanced would show drawing statistics instead. The world map switch could never
// display a model because none is loaded. Each page would show the material and page name,
// run the layout editor check and draw the player dashboard rows.
void DrawTedash(void) {
    ValMatrix m;
    if (!gTedashLayout) {
        return;
    }
    if ((u32)(gTedashMode - kTedashMaterialMap) <= 1) {
        UpdateTerrainPainting();
    }
    if (gTedashShowWorldMap && gTedashWorldMapModel != -1) {
        mrModelDraw(gTedashWorldMapModel);
    }
    ResetTransformMatrix(&m);
    SetRenderCamera(&m);
    SetupCameraProjection(1.0f, 1000.0f, 1.4396f);
    ClearTedashHover();
    UpdateTedashMaterialText();
    if (gTedashMode != kTedashMaterialMap && gTedashMode != kTedashRoadOpacity) {
        DrawTedashStats();
    }
    switch (gTedashMode) {
    case kTedashObjects:
        UpdateObjectStatistics();
        break;
    case kTedashAdvanced:
        UpdateAdvancedPage();
        break;
    case kTedashMaterialMap:
        UpdateMaterialMapPage();
        break;
    case kTedashRoadOpacity:
        UpdateRoadOpacityPage();
        break;
    }
    const char* mode = GetTedashModeName(gTedashMode % 4);
    DrawTedashText(gTedashLayout->Find("mode_button"), mode);
    gTedashLayout->Edit();
    DrawPlayerDashRows(0);
    FlushDashDrawing();
}

// Unused: with the layout loaded, the editor would accept keys to rotate the brush, edit or save
// the layout and change display options. Left and Right would cycle scenery layers on Objects.
// On any page either direction would clear the selected item and cancel pointing and dragging.
int HandleTedashKey(int key) {
    ILayout* layout = gTedashLayout;
    if (layout) {
        switch (key) {
        case kKeyLeft:
        case kKeyRight:
            if (gTedashMode == kTedashObjects) {
                CycleTedashObjectLayer(key == kKeyLeft ? -1 : 1);
            }
            gTedashCursor.s.op = 8;
            gTedashCursor.hover[0] = 0;
            gTedashSelection = -1;
            gTedashCursor.clicked[0] = 0;
            break;
        case 5:
            layout->ToggleEdit();
            break;
        case 'e':
            RotateCurrentBrush(6);
            break;
        case 's':
            layout->Save();
            break;
        case 'n':
            gDebugGroundLayerDraw = !gDebugGroundLayerDraw;
            break;
        case 'w':
            gTedashShowWorldMap = !gTedashShowWorldMap;
            break;
        case 'm':
            break;
        default:
            return 0;
        }
        return 1;
    }
    return 0;
}

// Register a drawing counter by name so the panel could read its current value until race cleanup.
// A prebuilt swell map would skip registration. No US track supplies one.
// The recorded peak stays at zero because the editor never opens.
void AddTedashStat(const char* name, u32* value) {
    if (HasSwlmap()) {
        return;
    }
    Stat stat;
    SafeStrCopy(stat.name, name, 0x20);
    stat.value = value;
    stat.peak = 0;
    gTedashStats.Push(stat);
}

// Unused: Entering the editor would set the brush to its original size and mark the panel open.
// Nothing checks whether the panel is marked open.
void EnterTedash(void) {
    gTedashActive = 1;
    gTedashBrushScale = 1;
}

// Unused: Leaving the editor would mark the panel closed.
void LeaveTedash(void) { gTedashActive = 0; }
