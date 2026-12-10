#ifndef GAME_LOG_H
#define GAME_LOG_H
// log.cpp: the debug log and the fatal-error exit. Names are guesses.

#ifdef __cplusplus
extern "C" {
#endif

int LogBuildInfo(void);
void CloseLogFile(void);
void DebugPrint(const char* fmt, ...);  // debug print
void Abend(const char* msg);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)

#ifdef __cplusplus
}
#endif

#endif
