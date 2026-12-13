// Runs the real HudMeters.asi without the game. Built two times: as ViceHook.dll with a small model of the scores
// (/LD), and as the program that loads both. The model is our own; it has no code of the game.
#undef NDEBUG
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#ifdef _USRDLL
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static void (*g_main)();
static KeyHandler g_keys;
static uint64_t g_id, g_args[8], g_ret[16];
static int g_n, g_frame, g_relWrites, g_stateWrites, g_profileWrites, g_texts;
static bool g_loading = true, g_locked, g_focus;
static WORD g_pad;  // the buttons of the controller
static float g_lowest;  // the lower edge of the lowest thing on the screen
static uint32_t g_thread = 7;
static float g_profile[2] = {-47.1f, -50.6f};
static int g_rel = 100, g_state = 3, g_top = 100;
static std::string g_backups;  // the folder where a backup must be before the first write

static bool hasBackup() {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((g_backups + "\\2*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    return h != INVALID_HANDLE_VALUE;
}
static std::string g_taps;  // one key in each frame
static void tap(int key) { g_taps += static_cast<char>(key); }
static void press() {
    if (g_taps.empty()) return;
    const DWORD key = static_cast<unsigned char>(g_taps[0]);
    g_taps.erase(0, 1);
    g_keys(key, 1, 0, 0, 0, 0, 0), g_keys(key, 1, 0, 0, 0, 1, 1);
}
static void expect(bool ok, const char* what) {
    printf("%s  %s   (profile %.1f %.1f, relationship %d state %d)\n", ok ? "ok  " : "FAIL", what, g_profile[0], g_profile[1], g_rel, g_state);
    fflush(stdout);
    if (!ok) ExitProcess(1);
}
// The test, by time: one step every 1.5 seconds.
static void step(int n) {
    switch (n) {
        case 0: tap(VK_F12); tap(VK_RIGHT); break;  // the menu during a load
        case 1: expect(!g_profileWrites && !hasBackup(), "no write while the game loads"); tap(VK_F12); g_loading = false; break;
        case 4: expect(g_texts == 0, "dynamic meters are hidden at load"); g_rel = 95; break;
        case 5: expect(g_texts > 0, "a change shows the meter"); g_rel = 100; tap(VK_F12); tap(VK_RIGHT); tap(VK_RIGHT); break;
        case 6: expect(g_profileWrites == 1 && g_profile[0] == -46 && g_profile[1] == -50.6f, "two presses are one write"); tap(VK_DOWN); tap(VK_DOWN); tap(VK_DOWN); tap(VK_DOWN); tap(VK_LEFT); break;
        case 7: expect(g_relWrites == 1 && g_rel == 61 && g_state == 2 && g_stateWrites == 1, "jump to a level sets score and level"); g_top = 60; tap(VK_LEFT); tap(VK_RIGHT); tap(VK_RIGHT); break;
        case 8: expect(g_rel == 60 && g_state == 1, "the limit of the story wins"); g_top = 100; tap(VK_DOWN); tap(VK_DOWN); tap(VK_RETURN); break;
        case 9: expect(g_rel == 100 && g_state == 3 && std::fabs(g_profile[0] + 47.1f) < 0.001f, "undo brings back the scores at load"); g_locked = true; break;
        case 10: tap(VK_UP); tap(VK_LEFT); break;
        case 11: expect(g_rel == 100, "a locked relationship is left alone"); g_locked = false; g_thread = 8; g_rel = 40; g_state = 1; break;
        case 15: tap(VK_F12); tap(VK_F12); tap(VK_DOWN); tap(VK_RETURN); break;
        case 16: expect(g_rel == 40 && g_state == 1, "another save has its own undo"); tap(VK_UP); tap(VK_RIGHT); break;  // lock
        case 17: g_rel = 70; g_state = 2; break;
        case 18: expect(g_rel == 40 && g_state == 1, "a locked score goes back"); g_locked = true; g_rel = 70; break;
        case 19: expect(g_rel == 70, "the story lock comes before the lock of the player"); g_rel = 40; g_locked = false; break;
        case 20: tap(VK_UP); tap(VK_UP); tap(VK_RIGHT); break;
        case 21: expect(g_rel == 41, "the menu moves a locked score"); g_rel = 20; g_state = 0; break;
        case 22: expect(g_rel == 41 && g_state == 1, "the lock holds the new score"); g_thread = 9; g_rel = 90; g_state = 3; break;
        case 25: expect(g_rel == 90, "a lock holds the score of the save that is loaded"); g_rel = 95; break;
        case 26: expect(g_rel == 90, "and it works there too"); tap(VK_DOWN); tap(VK_DOWN); tap(VK_RIGHT); break;  // unlock
        case 27: g_rel = 95; break;
        case 28:
            expect(g_rel == 95, "without the lock the game changes the score");
            tap(VK_F12);
            break;
        case 29: expect(g_lowest > 0.87f && g_lowest < 0.89f, "the meters are low"); g_focus = true; break;
        case 30: expect(g_lowest > 0.76f && g_lowest < 0.78f, "they make room for the menu of a person"); g_focus = false; break;
        case 31: expect(g_lowest > 0.87f && g_lowest < 0.89f, "and they go down again"); g_rel = 96, g_pad = 0x0008; break;  // a change keeps the meter on the screen
        case 32: expect(g_lowest > 0.68f && g_lowest < 0.70f, "D-pad right: more room for the menu of the partner"); g_pad = 0x0208; break;
        case 33: expect(g_lowest > 0.68f && g_lowest < 0.70f, "RB in that menu changes nothing"); g_pad = 0; break;
        case 34: expect(g_lowest > 0.87f && g_lowest < 0.89f, "down again"); g_rel = 95, g_pad = 0x0200; break;
        case 35: g_pad = 0x0208; break;
        case 36: expect(g_lowest > 0.87f && g_lowest < 0.89f, "RB and then D-pad right is for another mod"); puts("fake game: passed"); fflush(stdout); ExitProcess(0);
    }
}

#define API extern "C" __declspec(dllexport)
API void scriptRegister(HMODULE, void (*m)()) { g_main = m; }
API void scriptUnregister(HMODULE) {}
API void runMain(const char* backups) { g_backups = backups; g_main(); }
API void scriptWait(DWORD) {
    static ULONGLONG start = GetTickCount64();
    static int done = -1;
    Sleep(5);
    g_frame++;
    if (const int n = static_cast<int>((GetTickCount64() - start) / 1500); n > done) step(done = n);
    press();
    g_texts = 0, g_lowest = 0;
}
API void nativeInit(uint64_t id) { g_id = id, g_n = 0; }
API void nativePush64(uint64_t v) { g_args[g_n++] = v; }
API BOOL nativeExists(uint64_t) { return TRUE; }
API uint64_t* nativeCall() {
    uint64_t& r = g_ret[0];
    r = 0;
    auto put = [&](float f) { memcpy(&r, &f, 4); };
    const int who = g_n && static_cast<uint32_t>(g_args[0]) == 0x2FE5AF54;
    switch (g_id) {
        case 0x6F9A64F38E2B40A7: r = g_loading; break;
        case 0x6471F11FF69D8A77: r = 1; break;
        case 0x726FFB7950D1EB82: r = 0x257E5BAC; break;
        case 0x9410969FAAADA3CB: r = g_thread; break;
        case 0xDBC5FD94E329B1B7: assert(!g_loading), put(g_profile[who]); break;
        case 0xF06CA07CB9FA3991: r = g_focus; break;
        case 0x90E741FD01D39097: put(static_cast<float>(g_rel)); break;
        case 0x079CC8ACD422F8FD: r = static_cast<uint64_t>(g_state); break;
        case 0x7FDE211BF54D8DD8: r = g_locked; break;
        case 0x3BD829C2732F126A: r = g_args[0] == 0x8D39A637 ? 21 : g_args[0] == 0x7B63028A ? 61 : g_args[0] == 0xF1ACEF1C ? 86 : 0; break;
        case 0x4FA3A918D3A62600:
            assert(g_n == 2 && hasBackup()), g_profileWrites++;
            memcpy(&g_profile[who], &g_args[1], 4);
            break;
        case 0xE511D254B392363D:
            assert(g_n == 2 && g_args[1] == 0 && hasBackup() && !g_locked), g_relWrites++;
            g_rel = min(g_top, static_cast<int>(g_args[0]));
            break;
        case 0x3F29BC097139E9E0: assert(g_n == 1 && g_args[0] < 4 && !g_locked), g_stateWrites++, g_state = static_cast<int>(g_args[0]); break;
    }
    return g_ret;
}
API void keyboardHandlerRegister(KeyHandler h) { g_keys = h; }
API void keyboardHandlerUnregister(KeyHandler) {}
API void showNotification(const char* s) { puts(s); }
API BOOL getPadState(WORD* p) { return p[0] = g_pad, TRUE; }
API void blockGameInput(uint32_t) {}
API void drawRect(float, float y, float, float h, uint32_t) { g_lowest = max(g_lowest, y + h); }
API void drawText(const char*, float, float, float, uint32_t, int) { g_texts++; }
API int createTexture(const char* path) { return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? -1 : 0; }
API void drawImage(int, float, float, float, float, float) {}
#else
int main() {  // run in build\fake
    char here[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, here);
    const std::string base = here, saves = base + "\\CNF-Larp-Community\\data\\7952987A\\saves";
    SetEnvironmentVariableA("LOCALAPPDATA", here);
    _putenv_s("LOCALAPPDATA", here);
    for (size_t i = base.size(); i != std::string::npos; i = saves.find('\\', i + 1)) CreateDirectoryA(saves.substr(0, i).c_str(), nullptr);
    CreateDirectoryA(saves.c_str(), nullptr);
    FILE* f = fopen((saves + "\\slot").c_str(), "wb");
    assert(f);
    fputs("a save", f), fclose(f);
    HMODULE vh = LoadLibraryA((base + "\\ViceHook.dll").c_str());
    assert(vh && LoadLibraryA((base + "\\HudMeters.asi").c_str()));
    reinterpret_cast<void (*)(const char*)>(GetProcAddress(vh, "runMain"))((base + "\\HudMeters\\backups").c_str());
}
#endif
