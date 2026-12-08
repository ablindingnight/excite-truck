// Save data on NAND ("rmemcard", 0x802E86D4-0x802E98C8): reads the save file, checks the banner, asks the
// player through the NAND dialogs (no space, too many files, corrupted file, ...) and writes the banner and
// the save asynchronously (create, open, write, close) from a state machine polled by the frame callback,
// blocking with a timeout where the caller needs a result. Names are guesses apart from the strings.
#include "game/common.h"
#include <revolution/NAND/NANDCheck.h>
#include <revolution/NAND/NANDCore.h>
#include <revolution/NAND/NANDOpenClose.h>
#include <revolution/NAND/nand.h>

namespace {
extern char kPackBanner[];
extern char kBannerResource[];
extern char kBannerName[];
extern char kNandFailure[];
extern char kStartWrite[];
extern char kCloseComplete[];
extern char kWrote[];
extern char kWriteComplete[];
extern char kCloseStart[];
extern char kOpenComplete[];
extern char kWriteStart[];
extern char kCreateComplete[];
extern char kOpenStart[];
extern char kCreateStart[];
}

extern "C" {
void* memcpy(void* dst, const void* src, size_t n);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal
s32 GetMilliseconds(void);                   // milliseconds
void ResetSystem(int a);
void RegisterResetCallback(int (*cb)(int, int), const char* name);
const char* GetLocalizedString(const char* key);  // localized text
void fn_80127464(void);
void RegisterBackgroundTask(void (*cb)(void), const char* name);
void RemoveBackgroundFunction(void (*cb)(void));
void SetMemAlignment(int a);
void UseMem2ForNextAlloc(void);
void ResetMemCardChunks(void);
void fn_802E6B94(void);
void ReleaseResource(void* p);
void WaitForResourceSet(const char* name);
void* ResourceGet(const char* name, u32 type, void* a, s32* size, int b, int c);
int IsHomeButtonActive(void);

s32 NANDCreateAsync(const char* path, u8 perm, u8 attr, void (*cb)(s32, void*), void* block);
}

void* operator new[](size_t size, const char* name);
void operator delete[](void* p);

struct DialogButton {
    const char* label;  // offset 0x0
    s32 result;         // offset 0x4
};

struct Dialog {
    const char* id;       // offset 0x0
    const char* text;     // offset 0x4
    const char* lyt;      // offset 0x8
    s32 aC;               // offset 0xC
    s32 a10;              // offset 0x10
    s32 count;            // offset 0x14
    DialogButton btn[4];  // offset 0x18
};

class DialogHost {
public:
    virtual void Open(void);           // 0x8
    virtual void Close(void);          // 0xC
    virtual int Run(Dialog* d);        // 0x10
};

// One asynchronous file write.
struct Writer {
    s32 state;         // offset 0x0
    u32 len;           // offset 0x4
    const void* buf;   // offset 0x8
    char name[0x100];  // offset 0xC
    u8 file[0x8C];     // offset 0x10C
    void* user;        // offset 0x198: command block
    u8 block[0xB4];    // offset 0x19C
    u8 done;           // offset 0x250
    s32 result;        // offset 0x254
    s32 err;           // offset 0x258
};

struct SaveTask {
    SaveTask(void) {  // run by the unit's static initializer for gMemcardSaveTask
        state = 0;
        w.state = 1;
    }
    s32 state;          // offset 0x0
    Writer w;           // offset 0x4
    void* banner;       // offset 0x260
    s32 bannerSize;     // offset 0x264
    const void* data;   // offset 0x268
    s32 size;           // offset 0x26C
    char name[0x100];   // offset 0x270
    u8 pad370[8];
};

const char* gMemcardSavingText[] = {
    "Saving...",
    "Do not turn off your console or press the POWER Button!",
    0,
};

Dialog gMemcardDialogs[8] = {
    {"", "NAND:NOSAVING", "mc_savefile.lyt", 0, 0, 2, {{"NAND:YES", 1}, {"NAND:CANCEL", 0}}},
    {"", "NAND:CORRUPTED", 0, 0, 0, 2, {{"NAND:CONTINUE_NOLOAD", 0}, {"NAND:DELETE_FILE", 1}}},
    {"", "NAND:SYS_INSSPACE", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:SYS_INSINODE", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:WEAR_CORRUPT", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:MAXFILES", 0, 0, 0, 1, {{"NAND:CANCEL", 0}}},
    {"", "NAND:MAXBLOCKS", 0, 0, 0, 1, {{"NAND:CANCEL", 0}}},
    {"", "NAND:SAVEFILE_OK", "mc_savefile.lyt", 0, 0, 2, {{"NAND:YES", 1}, {"NAND:NO", 0}}},
};

ModuleTag lbl_80560018;
u8* gMemcardAsyncBuffer;       // async buffer
DialogHost* lbl_80560024;
u8 lbl_80560028;
s32 lbl_8056002C;       // dialog nesting
const char* lbl_80560030;  // file name
u8 lbl_80560034;        // saving disabled
u8 lbl_80560035;
SaveTask gMemcardSaveTask;

// Keeps the file name for the delete dialog while a read is in progress.
struct FileNameGuard {
    FileNameGuard(const char* name) { lbl_80560030 = name; }
    ~FileNameGuard(void) { lbl_80560030 = 0; }
};

static inline void StrCopyN(char* d, const char* s, int n) {
    char* p = d;
    int c = n;
    while ((*p++ = *s++) != '\0') {
        if (--c <= 0) {
            p[-1] = '\0';
            break;
        }
    }
}

extern "C" {

void ProcessSaveTask(void);
int BlockOnSaveTask(const char* what, void (*poll)(void));

void OpenNandDialogHost(void) {
    lbl_80560024->Open();
    lbl_80560028 = 1;
}

void CloseNandDialogHost(void) {
    lbl_80560024->Close();
    lbl_80560028 = 0;
}

int RunTranslatedNandDialog(const Dialog* d) {
    Dialog c = *d;
    c.text = GetLocalizedString(c.text);
    Dialog* p = &c;
    for (int i = 0; i < 4; i++) {
        if (d->btn[0].label) {
            p->btn[0].label = GetLocalizedString(d->btn[0].label);
        }
        d = (const Dialog*)((const u8*)d + 8);
        p = (Dialog*)((u8*)p + 8);
    }
    return lbl_80560024->Run(&c);
}

void MemCardEndCallback(void) { fn_80127464(); }

void AcquireNandDialogHost(void) {
    if (lbl_8056002C == 0) {
        OpenNandDialogHost();
    }
    lbl_8056002C++;
}

void fn_802E8874(void) {
    if (--lbl_8056002C == 0) {
        CloseNandDialogHost();
    }
}

int ShowNandDialog(int which) {
    AcquireNandDialogHost();
    int r = RunTranslatedNandDialog(&gMemcardDialogs[which]);
    fn_802E8874();
    return r;
}

int fn_802E88D8(void) {
    if (ShowNandDialog(0)) {
        lbl_80560034 = 1;
        return 1;
    }
    return 0;
}

void ReturnToWiiMenu(void) { ResetSystem(1); }

void ValidateMemoryCardSpace(s32 size) {
    u32 answer = 0;
    s32 r = NANDCheck((u32)((size + 0x3FFF) / 0x4000 + 4), (u32)2, (u32*)&answer);
    if (r == 0) {
    retry:
        if (answer & 1) {
            DebugPrint("rmemcard: exceeded maximum file size in home dir");
        }
        if (answer & 2) {
            DebugPrint("rmemcard: exceeded maximum files/directories in home dir");
        }
        if (answer & 0xF) {
            int which = 3;
            if (answer & 5) {
                which = 2;
            }
            if (ShowNandDialog(which)) {
                ReturnToWiiMenu();
                return;
            }
            if (!fn_802E88D8()) {
                goto retry;
            }
        } else {
            if (ShowNandDialog(7)) {
                return;
            }
            if (!fn_802E88D8()) {
                goto retry;
            }
        }
    } else {
        DebugPrint("rmemcard: NANDCheck returns %d", r);
    }
}

int test_banner_ok(void) {
    u8 file[0x8C];
    int ok = 0;
    s32 r = NANDOpen((const char*)("banner.bin"), (NANDFileInfo*)file, (u8)1);
    if (r == 0) {
        u32 len = 0;
        if (NANDGetLength((NANDFileInfo*)file, (u32*)&len) == 0) {
            if (len == 0xF0A0) {
                DebugPrint("rmemcard: test_banner_ok: banner is ok");
                ok = 1;
            } else {
                DebugPrint("rmemcard: test_banner_ok: banner wrong length (%d != %d)", len, 0xF0A0);
            }
        } else {
            DebugPrint("rmemcard: test_banner_ok: banner length cannot be read.");
        }
        NANDClose((NANDFileInfo*)file);
    } else {
        DebugPrint("rmemcard: test_banner_ok: can't open banner (%d)", r);
    }
    return ok;
}

int ValidateNANDFile(const char* name) {
    u8 file[0x8C];
    int ok = 0;
    if (NANDOpen((const char*)name, (NANDFileInfo*)file, (u8)1) == 0) {
        ok = 1;
        NANDClose((NANDFileInfo*)file);
    }
    return ok;
}

void DeleteSaveFile(const char* name) {
    DebugPrint("rmemcard: deleting %s", name);
    s32 r = NANDDelete((const char*)name);
    if (r != 0) {
        DebugPrint("rmemcard: NANDDelete returned %d! (%s)", r, name);
    }
}

void DeleteMemCardFiles(void) {
    if (lbl_80560030) {
        DeleteSaveFile(lbl_80560030);
        DeleteSaveFile("banner.bin");
    } else {
        DebugPrint("rmemcard: g_filename not set for delete file!");
    }
}

int PromptDeleteCorruptSave(void) {
    for (;;) {
        if (ShowNandDialog(1)) {
            DeleteMemCardFiles();
            return 1;
        }
        if (fn_802E88D8()) {
            return 0;
        }
    }
}

void PromptNandWearCorrupt(void) {
    for (;;) {
        if (ShowNandDialog(4)) {
            ReturnToWiiMenu();
            return;
        }
        if (fn_802E88D8()) {
            return;
        }
    }
}

int RegisterResetHandler(int phase, int mode) {
    if (phase == 1) {
        BlockOnSaveTask("reset hander", ProcessSaveTask);
    }
    return 0;
}

void InitializeMemoryCard(void) {
    s32 r = NANDInit();
    if (r != 0) {
        GamePanic("rmemcard: NANDInit returns %d", r);
    }
    UseMem2ForNextAlloc();
    SetMemAlignment(0x80);
    gMemcardAsyncBuffer = new ("mc_async") u8[0x55730];
    ResetMemCardChunks();
    RegisterBackgroundTask(ProcessSaveTask, "memcard");
    RegisterResetCallback(RegisterResetHandler, "NAND");
}

void EndMemoryCardOperation(void) {
    BlockOnSaveTask("MemCardEnd", MemCardEndCallback);
    RemoveBackgroundFunction(ProcessSaveTask);
    fn_802E6B94();
    delete[] gMemcardAsyncBuffer;
    gMemcardAsyncBuffer = 0;
}

void SetNandDialogHost(DialogHost* h) { lbl_80560024 = h; }

int fn_802E8D84(void) { return 1; }

}  // extern "C"

bool lbl_8055D255 = true;  // first read

extern "C" {

int ReadMemoryCardFile(const char* name, void* dst, s32 size) {
    u8 file[0x8C];
    FileNameGuard guard(name);
    if (!BlockOnSaveTask("MemCardReadFile", MemCardEndCallback)) {
        return 0;
    }
    const bool first = lbl_8055D255;
    lbl_8055D255 = false;
    int banner = test_banner_ok();
    int have = ValidateNANDFile(name);
    if (!banner && !have) {
        DebugPrint("rmemcard: new user, missing both banner and memcard");
        if (first) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    if (!banner || !have) {
        DebugPrint("rmemcard: new user, missing either banner or memcard");
        if (PromptDeleteCorruptSave()) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    s32 r = NANDOpen((const char*)name, (NANDFileInfo*)file, (u8)1);
    if (r != 0) {
        DebugPrint("rmemcard: NANDOpen (R) returns %d", r);
        if (first) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    s32 got;
    if (gMemcardAsyncBuffer) {
        if (size > 0x55730) {
            GamePanic("memcard: too big for ASYNC_MEMCARD_BYTES (%d > %d)", size, 0x55730);
        }
        got = NANDRead((NANDFileInfo*)file, (void*)gMemcardAsyncBuffer, (u32)size);
        if (got == size) {
            memcpy(dst, gMemcardAsyncBuffer, size);
        }
    } else {
        got = NANDRead((NANDFileInfo*)file, (void*)dst, (u32)size);
    }
    if (got != size) {
        DebugPrint("rmemcard: NANDRead returns %d", got);
        NANDClose((NANDFileInfo*)file);
        if (got == -4) {
            PromptNandWearCorrupt();
        } else if (PromptDeleteCorruptSave()) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    r = NANDClose((NANDFileInfo*)file);
    if (r != 0) {
        DebugPrint("rmemcard: NANDClose returns %d", r);
        return 0;
    }
    return 1;
}

void HandleNANDWriteOperation(Writer* w);
void StartNandWrite(Writer* w, const char* name, const void* buf, u32 len);
int fn_802E91BC(Writer* w);
int fn_802E91AC(Writer* w);
void FinishSaveTask(SaveTask* t);
void FailSaveTask(SaveTask* t);

inline void ProcessSaveTask(void) {
    HandleNANDWriteOperation(&gMemcardSaveTask.w);
    SaveTask* t = &gMemcardSaveTask;
    switch (gMemcardSaveTask.state) {
    case 2:
        StartNandWrite(&t->w, kBannerName, t->banner, t->bannerSize);
        gMemcardSaveTask.state = 3;
        break;
    case 3:
        if (fn_802E91BC(&t->w)) {
            if (!fn_802E91AC(&t->w)) {
                StartNandWrite(&t->w, t->name, t->data, t->size);
                gMemcardSaveTask.state = 4;
            } else {
                FailSaveTask(t);
            }
        }
        break;
    case 4:
        if (fn_802E91BC(&t->w)) {
            if (!fn_802E91AC(&t->w)) {
                FinishSaveTask(t);
            } else {
                FailSaveTask(t);
            }
        }
        break;
    }
}

inline void FinishSaveTask(SaveTask* t) {
    ReleaseResource(t->banner);
    t->banner = 0;
    t->bannerSize = 0;
    t->data = 0;
    t->size = 0;
    t->state = 0;
}

inline void FailSaveTask(SaveTask* t) {
    ReleaseResource(t->banner);
    t->banner = 0;
    t->bannerSize = 0;
    t->data = 0;
    t->size = 0;
    t->state = 1;
}

inline int fn_802E91AC(Writer* w) { return w->state == 0; }

inline int fn_802E91BC(Writer* w) { return w->state < 2; }

inline void StartNandWrite(Writer* w, const char* name, const void* buf, u32 len) {
    w->buf = buf;
    w->len = len;
    StrCopyN(w->name, name, 0x100);
    w->user = w;
    w->err = 0;
    w->done = 0;
    w->result = 0;
    w->state = 2;
    DebugPrint(kStartWrite, len, name);
}

inline void SetWriteResult(s32 result, void* block);

// Starts one NAND call; a refused call ends the write.
#define NAND_START(call, name, next, closeOnFail)      {                                                         w->done = 0;                                          w->result = 0;                                        s32 r = call;                                         if (r != 0) {                                             DebugPrint(kNandFailure, name, r);             w->state = 0;                                         w->err = r;                                           if (closeOnFail) {                                        NANDClose((NANDFileInfo*)w->file);                               }                                                 } else {                                                  w->state = next;                                  }                                                 }

inline void HandleNANDWriteOperation(Writer* w) {
    s32 res;
    switch (w->state) {
    case 2:
        NAND_START(NANDCreateAsync(w->name, 0x30, 0, SetWriteResult, &w->user), kCreateStart, 3, 0);
        break;
    case 3:
        if (!w->done) {
            break;
        }
        res = w->result;
        if (res == 0 || res == -6) {
            NAND_START(NANDOpenAsync((const char*)w->name, (NANDFileInfo*)w->file, (u8)2, (NANDAsyncCallback)SetWriteResult, (NANDCommandBlock*)&w->user), kOpenStart, 4, 0);
        } else {
            if (res == -11) {
                lbl_80560034 = 1;
                ShowNandDialog(5);
            }
            res = w->result;
            DebugPrint(kNandFailure, kCreateComplete, res);
            w->err = res;
            w->state = 0;
        }
        break;
    case 4:
        if (!w->done) {
            break;
        }
        res = w->result;
        if (res == 0) {
            NAND_START(NANDWriteAsync((NANDFileInfo*)w->file, (const void*)w->buf, (u32)w->len, (NANDAsyncCallback)SetWriteResult, (NANDCommandBlock*)&w->user), kWriteStart, 5, 1);
        } else {
            DebugPrint(kNandFailure, kOpenComplete, res);
            w->err = res;
            w->state = 0;
        }
        break;
    case 5:
        if (!w->done) {
            break;
        }
        res = w->result;
        if (res == (s32)w->len) {
            NAND_START(NANDCloseAsync((NANDFileInfo*)w->file, (NANDAsyncCallback)SetWriteResult, (NANDCommandBlock*)&w->user), kCloseStart, 6, 1);
        } else {
            DebugPrint(kNandFailure, kWriteComplete, res);
            w->err = res;
            w->state = 0;
            NANDClose((NANDFileInfo*)w->file);
        }
        break;
    case 6:
        if (!w->done) {
            break;
        }
        res = w->result;
        if (res == 0) {
            w->state = 1;
            DebugPrint(kWrote, w->len, w->name);
        } else {
            DebugPrint(kNandFailure, kCloseComplete, res);
            w->err = res;
            w->state = 0;
            NANDClose((NANDFileInfo*)w->file);
        }
        break;
    }
}

inline void SetWriteResult(s32 result, void* block) {
    Writer* w = *(Writer**)block;
    w->result = result;
    w->done = 1;
}

int BlockOnSaveTask(const char* what, void (*poll)(void)) {
    s32 start = GetMilliseconds();
    while (gMemcardSaveTask.state >= 2) {
        s32 now = GetMilliseconds();
        if (now < start || now > (start + 4000)) {
            DebugPrint("rmemcard: (%s) timeout while blocking (%d ms)", what, now - start);
            return 0;
        }
        poll();
    }
    return 1;
}

inline void* LoadBanner(s32* size) {
    u8 tmp[8];
    WaitForResourceSet(kBannerResource);
    return ResourceGet(kPackBanner, 'RVBN', tmp, size, 0, 0);
}

int SaveGameFile(const char* name, const void* data, s32 size) {
    if (!BlockOnSaveTask("MemCardWriteFile", MemCardEndCallback)) {
        DebugPrint("rmemcard: block_for_ready fails on writefile!");
        return 0;
    }
    if (lbl_80560034) {
        DebugPrint("rmemcard: saving has been disabled");
        return 0;
    }
    memcpy(gMemcardAsyncBuffer, data, size);
    u8* buf = gMemcardAsyncBuffer;
    gMemcardSaveTask.state = 2;
    SaveTask* t = &gMemcardSaveTask;
    t->banner = LoadBanner(&t->bannerSize);
    t->data = buf;
    t->size = size;
    StrCopyN(t->name, name, 0x100);
    return 1;
}

void HandleMemcardAsyncError(void) {
    if (lbl_80560035 || IsHomeButtonActive()) {
        return;
    }
    s32 state = gMemcardSaveTask.state;
    lbl_80560035 = 1;
    if (state == 1) {
        switch (gMemcardSaveTask.w.err) {
        case 0:
            break;
        case -9:
            ShowNandDialog(6);
            break;
        case -11:
            ShowNandDialog(5);
            break;
        default:
            DebugPrint("rmemcard: unhandled async memcard error %d", gMemcardSaveTask.w.err);
            break;
        }
    }
    lbl_80560035 = 0;
    gMemcardSaveTask.w.err = 0;
}

void fn_802E986C(void) {}

void fn_802E9870(void) {}

void fn_802E9874(void) {}

void fn_802E9878(void) {}

void fn_802E987C(void) {}

void fn_802E9880(void) {}

void fn_802E9884(void) {}

void fn_802E9888(void) {}

}  // extern "C"

namespace {
// Keep these diagnostic strings in their retail order, including the retained duplicate labels.
char kPackBanner[16] = "out\\banner.bin";
char kBannerResource[16] = "mcbanner.res";
char kBannerName[12] = "banner.bin";
char kNandFailure[28] = "rmemcard: %s failed (%d)";
char kStartWrite[40] = "rmemcard: Starting to write %db to %s";
char kCloseComplete[16] = "NANDCloseAsync";
char kWrote[28] = "rmemcard: Wrote %db to %s";
char kWriteComplete[15] = "NANDWriteAsync";
char kCloseStart[15] = "NANDCloseAsync";
char kCloseRepeat[15] = "NANDCloseAsync";
char kOpenComplete[14] = "NANDOpenAsync";
char kWriteStart[15] = "NANDWriteAsync";
char kWriteRepeat[20] = "NANDWriteAsync";
__attribute__((aligned(4))) char kCreateComplete[16] = "NANDCreateAsync";
char kOpenStart[16] = "NANDOpenAsync";
char kOpenRepeat[16] = "NANDOpenAsync";
char kCreateStart[16] = "NANDCreateAsync";
char kCreateRepeat[16] = "NANDCreateAsync";
}
