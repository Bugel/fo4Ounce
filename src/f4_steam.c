// steam_api64. The GOG exe has the Steam code of the original and nothing of GOG's Galaxy; without Steam every use of it is skipped:
// SteamAPI_Init's answer is only stored (0x1414818a0), the SteamXxx() results are checked before use, and whether add-ons are there is
// found out by opening their files in Data (0x141481cb0). Lost: achievements, the overlay, the Creation Club's sign-in.
#include "f4_dev.h"
API uint8_t w_SteamAPI_Init(void) { return 0; }
API void w_SteamAPI_RunCallbacks(void) {}
API void w_SteamAPI_RegisterCallback(void *c, int id) {}
API void w_SteamAPI_UnregisterCallback(void *c) {}
API void w_SteamAPI_RegisterCallResult(void *c, uint64_t call) {}
API void w_SteamAPI_UnregisterCallResult(void *c, uint64_t call) {}
API void *w_SteamUser(void) { return NULL; }
API void *w_SteamApps(void) { return NULL; }
API void *w_SteamUserStats(void) { return NULL; }
API void *w_SteamFriends(void) { return NULL; }
