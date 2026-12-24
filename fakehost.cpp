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
#include <filesystem>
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
// Saves of runners, all below build\\fake. An old save is from before this session.
namespace fs = std::filesystem;
static fs::path saves(const char* runner) { return fs::path(g_backups).parent_path().parent_path() / "LOCALAPPDATA" / runner / "data\\7952987A\\saves"; }
static void save(const char* runner, bool old = false) {
    const fs::path f = saves(runner) / "1" / "SARC0001" / "0";
    fs::create_directories(f.parent_path());
    FILE* o = _wfopen(f.c_str(), L"wb");
    assert(o);
    fputs(runner, o), fclose(o);
    if (old) fs::last_write_time(f, fs::file_time_type::clock::now() - std::chrono::hours(1));
}
static std::string saved() {  // the runner whose saves are in the only backup
    std::string all;
    for (const auto& b : fs::directory_iterator(g_backups)) {
        char text[64] = "", from[512] = "";
        FILE* f = _wfopen((b.path() / "saves\\1\\SARC0001\\0").c_str(), L"rb");
        if (f) fgets(text, sizeof(text), f), fclose(f);
        f = _wfopen((b.path() / "from.txt").c_str(), L"rb");
        if (f) fgets(from, sizeof(from), f), fclose(f);
        all += strstr(from, text) ? text : "wrong from.txt";
    }
    return all;
}
static void setting(const wchar_t* value) { WritePrivateProfileStringW(L"HudMeters", L"saves", value, (fs::path(g_backups).parent_path() / "HudMeters.ini").c_str()); }
static std::string g_said;  // the last message on the screen
static bool said(const char* what) { return g_said.find(what) != std::string::npos; }
static bool untouched() { return !g_profileWrites && !g_relWrites && !hasBackup(); }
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
#ifdef TABS
// The menu with tabs, as ViceHook 0.15 draws it. The other test covers the rest of the mod.
static int g_menu;  // the menu is on the screen
static int g_polys, g_big, g_measured, g_disabled;  // in one frame: shapes, texts in our own font
static uint32_t g_block;
static std::string g_shown;  // the texts in our own font since the last tap
static void step(int n) {
    switch (n) {
        case 1: g_loading = false; break;
        case 2: expect(g_shown.find("HUD Meters on") != std::string::npos && g_said.empty(), "the message is a card in the look of the menu"); break;
        case 4: save("NewRunner"); g_polys = 0; break;
        case 5: break;
        case 6: expect(!g_polys && !g_texts && !g_big, "the card goes away"); tap(VK_F12); break;
        case 7: expect(g_polys > 20 && g_big > 20, "F12 opens the menu with tabs, in our own font"); expect(!g_measured, "an open menu measures no text again"); expect(g_block == 7 && g_disabled == 15, "the game does not get the keys, the mouse buttons, LB and RB"); tap(VK_RIGHT); tap('E'); tap(VK_DOWN); tap(VK_LEFT); break;
        case 8: expect(g_profileWrites == 1 && g_profile[0] == -47, "Profile: one point up"); expect(g_relWrites == 1 && g_rel == 61 && g_state == 2, "E, Relationship: jump to a level"); tap('Q'); g_pad = 0x0200; break;
        case 9: g_pad = 0; break;  // RB goes up: Relationship again
        case 10: tap(VK_UP); tap(VK_RETURN); break;  // around to Undo
        case 11: expect(g_rel == 100 && g_state == 3 && std::fabs(g_profile[0] + 47.1f) < 0.001f, "RB, and Undo at the end of the page"); g_pad = 0x0200; break;
        case 12: g_pad = 0x0240; break;  // RB + left stick closes; RB alone would go to Meters
        case 13: expect(!g_menu, "RB + left stick closes the menu"); g_pad = 0x0200; break;
        case 14: g_pad = 0; break;
        case 15: g_pad = 0x0200; break;
        case 16: g_pad = 0x0240; break;
        case 17: expect(g_menu, "and opens it"); g_pad = 0; break;
        case 18: tap(VK_DOWN); tap(VK_DOWN); tap(VK_RIGHT); break;  // still on the page Relationship: the level is already the highest
        case 19: g_rel = 70, g_state = 2; break;
        case 20: expect(g_rel == 70, "RB in a combination changed no tab"); tap(VK_DOWN); tap(VK_RIGHT); break;
        case 21: g_rel = 60, g_state = 1; break;
        case 22: expect(g_rel == 70, "the lock holds the score"); tap(VK_BACK); break;
        case 23: expect(!g_menu, "Backspace closes the menu"); expect(!g_block, "and the game gets its keys back"); tap(VK_F12); tap('E'); break;  // Meters
        case 24: g_rel = 70; g_pad = 0x0200; break;
        case 25: g_pad = 0x0208; break;  // RB + D-pad right is for another menu: the first row stays
        case 26: g_pad = 0; break;
        case 27: {
            char mode[16] = "";
            GetPrivateProfileStringA("HudMeters", "profile", "", mode, 16, (fs::path(g_backups).parent_path() / "HudMeters.ini").string().c_str());
            expect(g_menu && !strcmp(mode, "dynamic"), "RB + D-pad right changes nothing");
            tap(VK_RIGHT), tap(VK_ESCAPE);
            break;
        }
        case 28:
            expect(!g_menu, "Esc closes the menu");
            puts("fake game, menu with tabs: passed"); fflush(stdout); ExitProcess(0);
    }
}
#else
// The test, by time: one step every 1.5 seconds. The steps 101 to 115 come between 3 and 4.
static void step(int n) {
    constexpr int SAVES = 15;
    n = n < 4 ? n : n < 4 + SAVES ? 97 + n : n - SAVES;
    switch (n) {
        case 101: save("CNF-Larp-Community", true), save("NewRunner", true); tap(VK_F12); tap(VK_RIGHT); break;
        case 102: expect(untouched() && said("Nothing changed. Save the game by hand"), "no save from this session: no change"); setting(saves("CNF-Larp-Community").c_str()); tap(VK_RIGHT); break;
        case 103: expect(untouched() && said("Save the game by hand"), "old saves of another runner in the settings: no change"); setting(L"D:\\nothing\\saves"); tap(VK_RIGHT); break;
        case 104: expect(untouched() && said("is not a saves folder"), "a wrong path in the settings: no change"); setting(L""); save("CNF-Larp-Community"), save("NewRunner"); tap(VK_RIGHT); break;
        case 105: expect(untouched() && said("More than one saves folder"), "two folders in use: no change"); save("CNF-Larp-Community", true), save("NewRunner", true); for (int i = 0; i < 5; i++) tap(VK_DOWN); tap(VK_RIGHT); break;
        case 106: g_rel = 70; g_state = 2; break;
        case 107: expect(untouched() && g_rel == 70 && said("The lock waits. Save the game by hand"), "a lock waits for a save"); save("NewRunner"); break;
        case 112: expect(g_rel == 100 && g_state == 3 && saved() == "NewRunner", "after the save: a backup of only this runner, and the lock works"); tap(VK_RIGHT); for (int i = 0; i < 5; i++) tap(VK_UP); tap(VK_F12); break;
        case 113: g_thread = 6, g_relWrites = g_stateWrites = 0; break;  // another load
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
#endif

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
#ifdef TABS
    g_menu = g_polys = g_big = g_disabled = g_measured = 0, g_block = 0;
#endif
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
#ifdef TABS
        case 0xF863094301664992: assert(g_n == 3 && g_args[0] < 3 && g_args[2] == 1), g_disabled |= 1 << g_args[0]; break;
        case 0x11D6124E121B891A: assert(g_n == 2 && g_args[0] == 0), g_disabled |= 8; break;
#endif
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
API void showNotification(const char* s) { puts(g_said.assign(s).c_str()); }
API BOOL getPadState(WORD* p) { return p[0] = g_pad, TRUE; }
#ifdef TABS
API void blockGameInput(uint32_t what) { g_block = what; }
API void drawPoly(const float*, int n, uint32_t) { assert(n >= 3 && n <= 64), g_polys++; }
API void drawTextFont(const char* s, float, float, float, uint32_t, int, int font) { g_menu += !strcmp(s, "Options"), g_big += font >= 64, g_shown += s, g_shown += ' '; }
API float getTextWidthFont(const char* s, float size, int) { return g_measured++, static_cast<float>(strlen(s)) * size * 0.25f; }
API int createFont(const char* path, int, BOOL) { return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? -1 : 64; }
#else
API void blockGameInput(uint32_t) {}
#endif
API void drawRect(float, float y, float, float h, uint32_t) { g_lowest = max(g_lowest, y + h); }
API void drawText(const char*, float, float, float, uint32_t, int) { g_texts++; }
API int createTexture(const char* path) { return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? -1 : 0; }
API void drawImage(int, float, float, float, float, float) {}
#else
int main() {  // run in build\fake
    char here[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, here);
    const std::string base = here;
    for (const char* name : {"LOCALAPPDATA", "APPDATA"}) SetEnvironmentVariableA(name, (base + "\\" + name).c_str());  // never the real saves
    SetEnvironmentVariableA("LARP_DATA_DIR", nullptr);
    HMODULE vh = LoadLibraryA((base + "\\ViceHook.dll").c_str());
    assert(vh && LoadLibraryA((base + "\\HudMeters.asi").c_str()));
    reinterpret_cast<void (*)(const char*)>(GetProcAddress(vh, "runMain"))((base + "\\HudMeters\\backups").c_str());
}
#endif
