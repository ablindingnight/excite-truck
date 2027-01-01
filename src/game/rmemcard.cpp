// Wii system memory saves. The game keeps its data in foo.bar beside banner.bin. The save system
// in mcsys builds the file and checks its contents. This file handles NAND reads, writes and prompts.
// 1. Before reading, check for a 61,600-byte banner and a save that opens. If both checks fail on
//    the first read, check space for a new save. If just one fails, offer deletion of both files
//    or ask the player to confirm going on without saving. A short read also offers that choice.
//    A NAND wear error on read offers the Wii Menu or play without saving instead.
// 2. SaveGameFile copies the caller's data and returns success when queued. The memcard background
//    task writes the banner first, then the save. Each file goes through create, open, write and
//    close. NAND callbacks report each result so the task can advance. An existing file can be opened.
// 3. Reads and new writes wait for a pending write. They fail if more than four seconds pass
//    or the clock goes back before the start. Reset and shutdown also wait but proceed on timeout.
//    The timeout itself never cancels the write. Confirming play without saving, or hitting the
//    NAND file limit while creating a file, blocks later writes for the rest of the session.
// The old memory card callback setters run but do nothing. mcstatus shows the NAND dialogs on screen.
// Talks to: kernel, mcsys, bg, mcstatus, widgetwin, locale and res.
#include "game/bg.h"
#include <string.h>
#include "game/common.h"
#include "game/mcdialog.h"
#include "game/res.h"
#include "game/rmemcard.h"
#include "game/sysupdate.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/homebtn.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include <revolution/NAND/NANDCheck.h>
#include <revolution/NAND/NANDCore.h>
#include <revolution/NAND/NANDOpenClose.h>
#include <revolution/NAND/nand.h>
#include "game/mcsys.h"


// One asynchronous file write.
// Writer::state: one NAND file write (create, open, write, close). Each NAND_START names the next
// state. A refused or failed call stops in kWriterFailed with err set.
enum NandWriterState {
    kWriterFailed = 0,    // stopped on an error (err holds the NAND result)
    kWriterDone = 1,      // written (also the initial state)
    kWriterCreate = 2,    // start NANDCreateAsync
    kWriterCreating = 3,  // create done: start the open
    kWriterOpening = 4,   // open done: start the write
    kWriterWriting = 5,   // write done: start the close
    kWriterClosing = 6    // close done
};

// SaveTask::state: a save writes the banner file, then the data file.
enum SaveTaskState {
    kSaveIdle = 0,    // idle (also after a successful save)
    kSaveFailed = 1,  // a write failed; HandleMemcardAsyncError shows w.err
    kSaveStart = 2,
    kSaveBanner = 3,  // writing the banner
    kSaveData = 4     // writing the data
};

#include "game/strcopy.h"

extern u8 gSavingDisabled;
int ShowNandDialog(int which);
struct Writer;
void SetWriteResult(s32 result, void* block);
inline void ReportNandFailure(const char* what, s32 err);

// Starts one NAND call; a refused call ends the write. The game keeps the call's name twice at each of these four
// places, so something besides the failure report used it here; what that was is unknown.
#define NAND_START(call, name, next, closeOnFail)                                                                      \
    {                                                                                                                  \
        const char* what = name;                                                                                       \
        done = 0;                                                                                                      \
        result = 0;                                                                                                    \
        s32 r = call;                                                                                                  \
        if (r != 0) {                                                                                                  \
            Fail(name, r);                                                                                             \
            if (closeOnFail) {                                                                                         \
                NANDClose(&file);                                                                                      \
            }                                                                                                          \
        } else {                                                                                                       \
            state = next;                                                                                              \
        }                                                                                                              \
    }

struct Writer {
    // A NandWriterState.
    s32 state;         // offset 0x0
    u32 len;           // offset 0x4
    const void* buf;   // offset 0x8
    char name[0x100];  // offset 0xC
    NANDFileInfo file;  // offset 0x10C
    NANDCommandBlock block;  // offset 0x198
    // Set by SetWriteResult when the async call ends, with its return in result.
    u8 done;           // offset 0x250
    s32 result;        // offset 0x254
    // The NAND error Fail saved; HandleMemcardAsyncError shows some, then clears it.
    s32 err;           // offset 0x258

    // Copies the file name and keeps the caller's buffer pointer. Each
    // write starts with cleared status in the create state.
    void Start(const char* name, const void* buf, u32 len) {
        this->buf = buf;
        this->len = len;
        SafeStrCopy(this->name, name, 0x100);
        block.userData = this;
        err = 0;
        done = 0;
        result = 0;
        state = kWriterCreate;
        DebugPrint("rmemcard: Starting to write %db to %s", len, name);
    }
    // Advances the NAND write for SaveTask::Update as each create, open,
    // write or close request finishes.
    void Update(void) {
        s32 res;
        switch (state) {
        case kWriterCreate:
            NAND_START(NANDCreateAsync(name, NAND_PERM_RUSR | NAND_PERM_WUSR, 0,
                                       (NANDAsyncCallback)SetWriteResult, &block),
                       "NANDCreateAsync", kWriterCreating, 0);
            break;
        case kWriterCreating:
            if (!done) {
                break;
            }
            res = result;
            if (res == 0 || res == NAND_RESULT_EXISTS) {
                NAND_START(NANDOpenAsync(name, &file, NAND_ACCESS_WRITE,
                                         (NANDAsyncCallback)SetWriteResult, &block),
                           "NANDOpenAsync", kWriterOpening, 0);
            } else {
                // A full file table (MAXFILES) turns saving off and shows dialog 5 at once; the task's error also
                // stays set, and HandleMemcardAsyncError may show dialog 5 again.
                if (res == NAND_RESULT_MAXFILES) {
                    gSavingDisabled = 1;
                    ShowNandDialog(5);
                }
                res = result;
                Fail("NANDCreateAsync", res);
            }
            break;
        case kWriterOpening:
            if (!done) {
                break;
            }
            res = result;
            if (res == 0) {
                NAND_START(NANDWriteAsync(&file, buf, len, (NANDAsyncCallback)SetWriteResult,
                                          &block),
                           "NANDWriteAsync", kWriterWriting, 1);
            } else {
                Fail("NANDOpenAsync", res);
            }
            break;
        case kWriterWriting:
            if (!done) {
                break;
            }
            res = result;
            if (res == (s32)len) {
                NAND_START(
                    NANDCloseAsync(&file, (NANDAsyncCallback)SetWriteResult, &block),
                    "NANDCloseAsync", kWriterClosing, 1);
            } else {
                Fail("NANDWriteAsync", res);
                NANDClose(&file);
            }
            break;
        case kWriterClosing:
            if (!done) {
                break;
            }
            res = result;
            if (res == 0) {
                state = kWriterDone;
                DebugPrint("rmemcard: Wrote %db to %s", len, name);
            } else {
                Fail("NANDCloseAsync", res);
                NANDClose(&file);
            }
            break;
        }
    }
    // ReportNandFailure produces no output here. Sets state to kWriterFailed and saves the error in err.
    void Fail(const char* what, s32 error) {
        ReportNandFailure(what, error);
        state = kWriterFailed;
        err = error;
    }
    // Reports a stopped NAND writer on either completion or failure so the save task can check the outcome.
    int IsStopped(void) const { return state < kWriterCreate; }
    // Distinguishes a failed NAND write from a completed one before the save task advances or finishes.
    int IsFailed(void) const { return state == kWriterFailed; }
};

// Passes the failed NAND operation and error code to DebugPrint, which produces no output in this build.
inline void ReportNandFailure(const char* what, s32 err) {
    DebugPrint("rmemcard: %s failed (%d)", what, err);
}

struct SaveTask {
    // Starts the save task in kSaveIdle and its writer in kWriterDone.
    SaveTask(void) {  // run by the unit's static initializer for gMemcardSaveTask
        state = kSaveIdle;
        w.state = kWriterDone;
    }
    // Advances the async NAND save state machine for ProcessSaveTask, writing
    // banner.bin first and then the named save file before Finish or Fail.
    void Update(void) {
        w.Update();
        switch (state) {
        case kSaveStart:
            w.Start("banner.bin", banner, bannerSize);
            state = kSaveBanner;
            break;
        case kSaveBanner:
            if (w.IsStopped()) {
                if (!w.IsFailed()) {
                    w.Start(name, data, size);
                    state = kSaveData;
                } else {
                    Fail();
                }
            }
            break;
        case kSaveData:
            if (w.IsStopped()) {
                if (!w.IsFailed()) {
                    Finish();
                } else {
                    Fail();
                }
            }
            break;
        }
    }
    // After the data write succeeds, Update releases the banner and returns the task to idle.
    void Finish(void) {
        ReleaseResource(banner);
        banner = 0;
        bannerSize = 0;
        data = 0;
        size = 0;
        state = kSaveIdle;
    }
    // If either write fails, Update releases the banner and marks the task failed.
    void Fail(void) {
        ReleaseResource(banner);
        banner = 0;
        bannerSize = 0;
        data = 0;
        size = 0;
        state = kSaveFailed;
    }

    // A SaveTaskState.
    s32 state;          // offset 0x0
    Writer w;           // offset 0x4
    // The banner.bin data from LoadBanner, released when the save ends.
    void* banner;       // offset 0x260
    s32 bannerSize;     // offset 0x264
    // SaveGameFile's copy of the game data, in gMemcardAsyncBuffer.
    const void* data;   // offset 0x268
    s32 size;           // offset 0x26C
    // The save file's name; written after banner.bin.
    char name[0x100];   // offset 0x270
    u8 pad370[8];
};

const char* gMemcardSavingText[] = {
    "Saving...",
    "Do not turn off your console or press the POWER Button!",
    0,
};

McDialogCfg gMemcardDialogs[8] = {
    {"", "NAND:NOSAVING", "mc_savefile.lyt", 0, 0, 2, {{"NAND:YES", 1}, {"NAND:CANCEL", 0}}},
    {"", "NAND:CORRUPTED", 0, 0, 0, 2, {{"NAND:CONTINUE_NOLOAD", 0}, {"NAND:DELETE_FILE", 1}}},
    {"", "NAND:SYS_INSSPACE", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:SYS_INSINODE", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:WEAR_CORRUPT", 0, 0, 0, 2, {{"NAND:CONTINUE_NOSAVE", 0}, {"NAND:RETURN_TO_MENU", 1}}},
    {"", "NAND:MAXFILES", 0, 0, 0, 1, {{"NAND:CANCEL", 0}}},
    {"", "NAND:MAXBLOCKS", 0, 0, 0, 1, {{"NAND:CANCEL", 0}}},
    {"", "NAND:SAVEFILE_OK", "mc_savefile.lyt", 0, 0, 2, {{"NAND:YES", 1}, {"NAND:NO", 0}}},
};

u8* gMemcardAsyncBuffer;       // async buffer
IMcDialog* gNandDialogHost;
u8 gNandDialogHostOpen;
s32 gNandDialogDepth;       // dialog nesting
const char* g_filename;  // file name
u8 gSavingDisabled;        // saving disabled
u8 gHandlingMemcardError;
SaveTask gMemcardSaveTask;

// Keeps the file name for the delete dialog while a read is in progress.
struct FileNameGuard {
    // Makes the file being read available to the corrupt-save deletion prompt for the duration of the read.
    FileNameGuard(const char* name) { g_filename = name; }
    // Clears the saved deletion filename on scope exit, including an early return from the read.
    ~FileNameGuard(void) { g_filename = 0; }
};

void ProcessSaveTask(void);
int BlockOnSaveTask(const char* what, void (*poll)(void));

// Opens the NAND dialog host and sets the unread gNandDialogHostOpen flag. Nesting uses gNandDialogDepth.
void OpenNandDialogHost(void) {
    gNandDialogHost->Open();
    gNandDialogHostOpen = 1;
}

// Closes the NAND dialog host and clears the unread gNandDialogHostOpen flag when nesting returns to zero.
void CloseNandDialogHost(void) {
    gNandDialogHost->Close();
    gNandDialogHostOpen = 0;
}

// Copies the dialog, replaces its text and each of its four entry titles that is set with GetLocalizedString of it,
// runs the copy on gNandDialogHost and returns the result.
int RunTranslatedNandDialog(const McDialogCfg* dialog) {
    McDialogCfg translated_dialog = *dialog;
    translated_dialog.text = GetLocalizedString(translated_dialog.text);
    for (int i = 0; i < 4; i++) {
        if (dialog->entries[i].title) {
            translated_dialog.entries[i].title = GetLocalizedString(dialog->entries[i].title);
        }
    }
    return gNandDialogHost->Run(&translated_dialog);
}

// Keeps the system responsive while shutdown, reads or writes wait for an outstanding save.
void MemCardEndCallback(void) { KeepSystemAlive(); }

// Opens gNandDialogHost when gNandDialogDepth is zero, then increments the depth.
void AcquireNandDialogHost(void) {
    if (gNandDialogDepth == 0) {
        OpenNandDialogHost();
    }
    gNandDialogDepth++;
}

// Decrements the NAND dialog depth and closes the host only when the new depth is zero.
void LeaveNandDialog(void) {
    if (--gNandDialogDepth == 0) {
        CloseNandDialogHost();
    }
}

// Acquires the dialog host, runs translated gMemcardDialogs[which], releases the host and returns the result.
int ShowNandDialog(int which) {
    AcquireNandDialogHost();
    int r = RunTranslatedNandDialog(&gMemcardDialogs[which]);
    LeaveNandDialog();
    return r;
}

// Disables saving and returns one on a nonzero result from dialog zero.
// Otherwise returns zero without changing the flag.
int ConfirmDisableSaving(void) {
    if (ShowNandDialog(0)) {
        gSavingDisabled = 1;
        return 1;
    }
    return 0;
}

// Requests a return to the Wii Menu from the NAND space and wear dialogs. A reset callback can cancel it.
void ReturnToWiiMenu(void) { ResetSystem(1); }

// Checks with NANDCheck that a save of size bytes fits (its 16 KB blocks plus 4, and 2 inodes). Short of room it shows
// NAND:SYS_INSSPACE or NAND:SYS_INSINODE, where RETURN_TO_MENU goes to the Wii menu; with room, NAND:SAVEFILE_OK, where
// yes ends it. The other choice asks NAND:NOSAVING: yes turns saving off, cancel shows the first dialog again.
void ValidateMemoryCardSpace(s32 size) {
    u32 answer = 0;
    s32 r = NANDCheck((u32)((size + 0x3FFF) / 0x4000 + 4), 2, &answer);
    if (r == 0) {
        for (;;) {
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
                if (!ConfirmDisableSaving()) {
                    continue;
                }
                break;
            } else {
                if (ShowNandDialog(7)) {
                    return;
                }
                if (!ConfirmDisableSaving()) {
                    continue;
                }
                break;
            }
        }
    } else {
        DebugPrint("rmemcard: NANDCheck returns %d", r);
    }
}

// Returns 1 only if banner.bin opens and its length reads as 0xF0A0 bytes. All four diagnostics are silent.
int test_banner_ok(void) {
    NANDFileInfo file;
    int ok = 0;
    s32 r = NANDOpen("banner.bin", &file, NAND_ACCESS_READ);
    if (r == 0) {
        u32 len = 0;
        if (NANDGetLength(&file, &len) == 0) {
            if (len == 0xF0A0) {
                DebugPrint("rmemcard: test_banner_ok: banner is ok");
                ok = 1;
            } else {
                DebugPrint("rmemcard: test_banner_ok: banner wrong length (%d != %d)", len, 0xF0A0);
            }
        } else {
            DebugPrint("rmemcard: test_banner_ok: banner length cannot be read.");
        }
        NANDClose(&file);
    } else {
        DebugPrint("rmemcard: test_banner_ok: can't open banner (%d)", r);
    }
    return ok;
}

// Probes whether the named NAND file can be opened for reading, closing
// it immediately and returning 1 on success or 0 on failure.
int CanOpenNANDFileForRead(const char* name) {
    NANDFileInfo file;
    int ok = 0;
    if (NANDOpen(name, &file, NAND_ACCESS_READ) == 0) {
        ok = 1;
        NANDClose(&file);
    }
    return ok;
}

// Calls NANDDelete between a DebugPrint for the name and one for any error.
// Neither debug call produces output.
void DeleteSaveFile(const char* name) {
    DebugPrint("rmemcard: deleting %s", name);
    s32 r = NANDDelete(name);
    if (r != 0) {
        DebugPrint("rmemcard: NANDDelete returned %d! (%s)", r, name);
    }
}

// PromptDeleteCorruptSave requests deletion of the save and banner if a filename is set.
void DeleteMemCardFiles(void) {
    if (g_filename) {
        DeleteSaveFile(g_filename);
        DeleteSaveFile("banner.bin");
    } else {
        DebugPrint("rmemcard: g_filename not set for delete file!");
    }
}

// Shows the NAND:CORRUPTED dialog until it ends: choosing "NAND:DELETE_FILE" runs DeleteMemCardFiles and returns 1;
// the other choice goes to ConfirmDisableSaving: if saving is turned off it returns 0, else the dialog shows again.
int PromptDeleteCorruptSave(void) {
    for (;;) {
        if (ShowNandDialog(1)) {
            DeleteMemCardFiles();
            return 1;
        }
        if (ConfirmDisableSaving()) {
            return 0;
        }
    }
}

// Shows the NAND:WEAR_CORRUPT dialog until it ends: "NAND:RETURN_TO_MENU" calls ReturnToWiiMenu; the other choice
// goes to ConfirmDisableSaving, and if that does not turn saving off the dialog shows again.
void PromptNandWearCorrupt(void) {
    for (;;) {
        if (ShowNandDialog(4)) {
            ReturnToWiiMenu();
            return;
        }
        if (ConfirmDisableSaving()) {
            return;
        }
    }
}

// On phase 1, calls BlockOnSaveTask with ProcessSaveTask (ignoring the result and mode). Returns 0.
int NandResetHandler(int phase, int mode) {
    if (phase == 1) {
        BlockOnSaveTask("reset hander", ProcessSaveTask);
    }
    return 0;
}

// Runs NANDInit (a nonzero result is fatal), makes the 0x55730-byte "mc_async" buffer in MEM2 aligned to 0x80, resets
// the memory card chunks and registers ProcessSaveTask as the "memcard" background task and NandResetHandler as "NAND".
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
    RegisterResetCallback(NandResetHandler, "NAND");
}

// Stops polling even on timeout, removes ProcessSaveTask and calls the empty end hook.
// Frees the async buffer and clears its pointer regardless of the poll result.
void EndMemoryCardOperation(void) {
    BlockOnSaveTask("MemCardEnd", MemCardEndCallback);
    RemoveBackgroundFunction(ProcessSaveTask);
    MemCardSystemEndOperation();
    delete[] gMemcardAsyncBuffer;
    gMemcardAsyncBuffer = 0;
}

// Stores the NAND dialog host pointer. Removing the host clears it without closing or deleting the object.
void SetNandDialogHost(IMcDialog* h) { gNandDialogHost = h; }

// Always 1.
int IsMemCardPresent(void) { return 1; }

bool gFirstMemcardRead = true;

// Reads size bytes of the NAND file name into dst once any save in progress is done; returns 1 on success, else 0.
// A bad banner.bin with no file means a new user (space is checked on the first read); only one of them, or a short
// read, asks to delete the corrupt save (a -4 read shows the NAND wear dialog instead).
int ReadMemoryCardFile(const char* name, void* dst, s32 size) {
    NANDFileInfo file;
    FileNameGuard guard(name);
    if (!BlockOnSaveTask("MemCardReadFile", MemCardEndCallback)) {
        return 0;
    }
    const bool first = gFirstMemcardRead;
    gFirstMemcardRead = false;
    int banner = test_banner_ok();
    int memcard = CanOpenNANDFileForRead(name);
    if (!banner && !memcard) {
        DebugPrint("rmemcard: new user, missing both banner and memcard");
        if (first) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    if (!banner || !memcard) {
        DebugPrint("rmemcard: new user, missing either banner or memcard");
        if (PromptDeleteCorruptSave()) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    s32 r = NANDOpen(name, &file, NAND_ACCESS_READ);
    if (r != 0) {
        DebugPrint("rmemcard: NANDOpen (R) returns %d", r);
        if (first) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    // With a staging buffer, only a full read reaches dst. The direct path can leave partial data there.
    s32 got;
    if (gMemcardAsyncBuffer) {
        if (size > 0x55730) {
            GamePanic("memcard: too big for ASYNC_MEMCARD_BYTES (%d > %d)", size, 0x55730);
        }
        got = NANDRead(&file, gMemcardAsyncBuffer, (u32)size);
        if (got == size) {
            memcpy(dst, gMemcardAsyncBuffer, size);
        }
    } else {
        got = NANDRead(&file, dst, (u32)size);
    }
    // Close on both paths. A close error changes the result only after a full read.
    if (got != size) {
        DebugPrint("rmemcard: NANDRead returns %d", got);
        NANDClose(&file);
        if (got == -4) {
            PromptNandWearCorrupt();
        } else if (PromptDeleteCorruptSave()) {
            ValidateMemoryCardSpace(size);
        }
        return 0;
    }
    r = NANDClose(&file);
    if (r != 0) {
        DebugPrint("rmemcard: NANDClose returns %d", r);
        return 0;
    }
    return 1;
}

// Advances the shared save task in the background and while the reset handler waits for it.
inline void ProcessSaveTask(void) { gMemcardSaveTask.Update(); }

// Gets the writer from the command block, stores the asynchronous result and marks the command done.
inline void SetWriteResult(s32 result, void* block) {
    Writer* w = *(Writer**)block;
    w->result = result;
    w->done = 1;
}

// Polls until the save state falls below kSaveStart and returns 1. If the clock goes backwards or more than
// 4000 ms pass while waiting, calls silent DebugPrint and returns 0.
int BlockOnSaveTask(const char* what, void (*poll)(void)) {
    s32 start = GetMilliseconds();
    while (gMemcardSaveTask.state >= kSaveStart) {
        s32 now = GetMilliseconds();
        if (now < start || now > (start + 4000)) {
            DebugPrint("rmemcard: (%s) timeout while blocking (%d ms)", what, now - start);
            return 0;
        }
        poll();
    }
    return 1;
}

// Waits for mcbanner.res, then requests the RVBN banner resource and passes the caller's size pointer through.
inline void* LoadBanner(s32* size) {
    u32 version;
    WaitForResourceSet("mcbanner.res");
    return ResourceGet("out\\banner.bin", 'RVBN', &version, size, 0, 0);
}

// Waits for the previous save task (returns 0 on timeout or when gSavingDisabled), then copies size bytes of data into
// gMemcardAsyncBuffer and starts a save task (kSaveStart) with the banner, that data and name; returns 1.
int SaveGameFile(const char* name, const void* data, s32 size) {
    if (!BlockOnSaveTask("MemCardWriteFile", MemCardEndCallback)) {
        DebugPrint("rmemcard: block_for_ready fails on writefile!");
        return 0;
    }
    if (gSavingDisabled) {
        DebugPrint("rmemcard: saving has been disabled");
        return 0;
    }
    memcpy(gMemcardAsyncBuffer, data, size);
    u8* buf = gMemcardAsyncBuffer;
    gMemcardSaveTask.state = kSaveStart;
    SaveTask* t = &gMemcardSaveTask;
    t->banner = LoadBanner(&t->bannerSize);
    t->data = buf;
    t->size = size;
    SafeStrCopy(t->name, name, 0x100);
    return 1;
}

// The widget window checks for failed writes outside HOME and skips nested checks. File and block
// limits show dialogs. Other results are discarded silently. The check clears the stored error.
void HandleMemcardAsyncError(void) {
    if (gHandlingMemcardError || IsHomeButtonActive()) {
        return;
    }
    s32 state = gMemcardSaveTask.state;
    gHandlingMemcardError = 1;
    if (state == kSaveFailed) {
        switch (gMemcardSaveTask.w.err) {
        case NAND_RESULT_OK:
            break;
        case NAND_RESULT_MAXBLOCKS:
            ShowNandDialog(6);
            break;
        case NAND_RESULT_MAXFILES:
            ShowNandDialog(5);
            break;
        default:
            DebugPrint("rmemcard: unhandled async memcard error %d", gMemcardSaveTask.w.err);
            break;
        }
    }
    gHandlingMemcardError = 0;
    gMemcardSaveTask.w.err = 0;
}

// Ignores both the legacy status callback and the null passed at shutdown.
void MemCardSetStatusCallback(void (*callback)(int)) {}

// Discards the InitializeSaveMenu callback supplied during application setup.
void MemCardSetSaveMenuCallback(void (*callback)(CardTask*)) {}

// Ignores the legacy format prompt at startup and its removal at shutdown.
void MemCardSetFormatPromptCallback(int (*callback)(void)) {}

// Ignores the save-to-card prompt registration and the later null callback.
void MemCardSetSavePromptCallback(int (*callback)(void)) {}

// Discards the legacy overwrite prompt without asking the player to confirm a save.
void MemCardSetOverwritePromptCallback(int (*callback)(void)) {}

// Ignores the missing-card callback and its removal. NAND file checks are separate.
void MemCardSetNotFoundCallback(int (*callback)(void)) {}

// Ignores the out-of-room callback. NAND space checks select their own dialog.
void MemCardSetOutOfRoomCallback(int (*callback)(void)) {}

// Discards the corrupt-settings callback. The NAND read path has its own corrupt-save prompt.
void MemCardSetCorruptSettingsCallback(void (*callback)(void)) {}
