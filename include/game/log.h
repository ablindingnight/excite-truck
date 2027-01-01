#ifndef GAME_LOG_H
#define GAME_LOG_H
// Debug messages are silent. Fatal errors still stop the game.

int LogBuildInfo(void);
void CloseLogFile(void);
void DebugPrint(const char* fmt, ...);  // debug print
void Abend(const char* msg);
void GamePanic(const char* fmt, ...);  // fatal: DebugVPrint (stub), then Abend null-write + infinite loop

#endif
