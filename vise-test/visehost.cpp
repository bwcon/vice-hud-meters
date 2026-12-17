// The real HudMeters.asi in the offline core of VISE, loaded through VISE's own ViceHook.dll. A small model of the
// scores takes the place of the game. How to build it: CMakeLists.txt.
#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <vise/compat/vicehook_host.hpp>
#include <vise/native_registry.hpp>
#include <vise/offline_core.hpp>
#include <vise/offline_plugin_manager.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
static float g_profile[2] = {-47.1f, -50.6f};
static int g_rel = 100, g_state = 3;
static bool g_storyLock = false;
static uint64_t bits(float f) { uint32_t v; std::memcpy(&v, &f, 4); return v; }

struct Screen { int rects = 0, outlines = 0; std::vector<std::string> texts; } g_screen;
static void VISE_CALL rect(void*, float, float, float, float, float, float, float, float, float) { g_screen.rects++; }
static void VISE_CALL outline(void*, float, float, float, float, float, float, float, float, float, float) { g_screen.outlines++; }
static void VISE_CALL line(void*, float, float, float, float, float, float, float, float, float) {}
static void VISE_CALL text(void*, float, float, vise_str_view_t t, float, float, float, float, float, int32_t) { g_screen.texts.emplace_back(t.data, t.len); }
static void VISE_CALL measure(void*, vise_str_view_t, float, float* w, float* h) { *w = 100, *h = 16; }
static bool shows(const char* s) {
    for (const auto& t : g_screen.texts)
        if (t == s) return true;
    return false;
}
static void expect(bool ok, const char* what) {
    printf("%s  %s   (profile %.1f, relationship %d state %d, %d rectangles, %d texts)\n", ok ? "ok  " : "FAIL", what, g_profile[0], g_rel, g_state,
           g_screen.rects, static_cast<int>(g_screen.texts.size()));
    fflush(stdout);
    if (!ok) ExitProcess(1);
}

// The game functions of docs/SCORES.md.
static const uint64_t kNatives[] = {0x6471F11FF69D8A77, 0x726FFB7950D1EB82, 0x9410969FAAADA3CB, 0x6F9A64F38E2B40A7, 0x20D007B80AB8D37F, 0xDBC5FD94E329B1B7,
                                    0x6FD083FFCF8D1155, 0x8E7E5529D775CC9F, 0x4FA3A918D3A62600, 0x90E741FD01D39097, 0x079CC8ACD422F8FD, 0x7FDE211BF54D8DD8,
                                    0xD91F18C8268DCF73, 0x3BD829C2732F126A, 0xE511D254B392363D, 0x3F29BC097139E9E0};
static vise_status_t native(void* user, vise::core::NativeCallContext& c) noexcept {
    const int who = static_cast<uint32_t>(c.args[0]) == 0x2FE5AF54;
    uint64_t r = 0;
    switch (reinterpret_cast<uintptr_t>(user)) {
        case 0x6471F11FF69D8A77: r = 1; break;
        case 0x726FFB7950D1EB82: r = 0x257E5BAC; break;
        case 0x9410969FAAADA3CB: r = 7; break;
        case 0xDBC5FD94E329B1B7: r = bits(g_profile[who]); break;
        case 0x6FD083FFCF8D1155: r = g_profile[who] > -11 ? 7 : 2; break;
        case 0x90E741FD01D39097: r = bits(static_cast<float>(g_rel)); break;
        case 0x079CC8ACD422F8FD: r = static_cast<uint64_t>(g_state); break;
        case 0x7FDE211BF54D8DD8: r = g_storyLock; break;
        case 0x3BD829C2732F126A: r = c.args[0] == 0x8D39A637 ? 21 : c.args[0] == 0x7B63028A ? 61 : 86; break;
        case 0x4FA3A918D3A62600: std::memcpy(&g_profile[who], &c.args[1], 4); break;
        case 0xE511D254B392363D: g_rel = static_cast<int>(c.args[0]); break;
        case 0x3F29BC097139E9E0: g_state = static_cast<int>(c.args[0]); break;
    }
    c.set_return_u64(r, 0);
    return VISE_OK;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return puts("visehost FOLDER HudMeters.asi"), 2;
    const fs::path root = fs::absolute(argv[1]), saves = root / "CNF-Larp-Community/data/7952987A/saves";
    fs::remove_all(root);
    fs::create_directories(root / "plugins"), fs::create_directories(saves);
    std::ofstream(saves / "SARC0001") << "a save";
    _wputenv_s(L"LOCALAPPDATA", root.c_str());
    _wputenv_s(L"APPDATA", (root / "roaming").c_str());  // never the real saves
    fs::copy_file(VICEHOOK_DLL, root / "ViceHook.dll");
    fs::copy_file(argv[2], root / "plugins/HudMeters.asi");

    vise::core::NativeRegistry natives;
    for (uint64_t id : kNatives) natives.register_native(id, native, reinterpret_cast<void*>(static_cast<uintptr_t>(id)));
    vise::offline::Core core(nullptr, nullptr, true);
    core.set_native_registry(&natives);
    vise::compat::ViceHookHostAttachment bridge(core);
    expect(bridge.attach_from_search_dirs({root, root / "plugins"}), "VISE loads its ViceHook.dll");
    vise::offline::PluginManager plugins(core);
    expect(plugins.load_directory(root / "plugins").failures.empty(), "VISE loads the plugin");

    auto run = [&](int ms) {  // the game for some time, then one picture
        for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(8)) core.dispatch(0.008);
        g_screen = {};
        vise_draw_api_v1 draw{};
        draw.size = sizeof(draw), draw.viewport_width = 1920, draw.viewport_height = 1080;
        draw.draw_rect = rect, draw.draw_rect_outline = outline, draw.draw_line = line, draw.draw_text = text, draw.measure_text = measure;
        core.dispatch_hud(&draw);
    };
    auto tap = [&](int key) {  // from another thread, as VISE does it
        std::thread([&] { core.dispatch_key(key, true, 0), core.dispatch_key(key, false, 0); }).join();
        run(50);
    };
    run(5500);
    expect(!shows("RELATIONSHIP"), "dynamic meters are hidden at load");
    g_rel = 95;
    run(1500);
    expect(shows("RELATIONSHIP") && shows("-5") && !g_screen.outlines, "a change shows the meter, with a plain minus and no empty picture frames");
    tap(VK_F12);
    expect(shows("HUD METERS") && shows("<") && shows(">"), "F12 opens the menu");
    for (int i = 0; i < 3; i++) tap(VK_DOWN);
    tap(VK_LEFT);  // the relationship from 95 to 94
    run(1000);
    expect(g_rel == 94 && g_state == 3 && !fs::is_empty(root / "HudMeters/backups"), "the menu writes the score, after a backup");
    tap(VK_DOWN), tap(VK_DOWN), tap(VK_RIGHT);
    g_rel = 60, g_state = 1;
    run(1500);
    expect(g_rel == 94 && g_state == 3, "the lock puts the score back");
    tap(VK_DOWN), tap(VK_UP), tap(VK_RIGHT), tap(VK_F12);  // unlock and close
    // The page in VISE Menu.
    const HMODULE menu = LoadLibraryW(MENU_DLL);
    const auto rows = reinterpret_cast<int (*)()>(GetProcAddress(menu, "testRows")), pages = reinterpret_cast<int (*)()>(GetProcAddress(menu, "testPages"));
    const auto value = reinterpret_cast<int (*)(const char*)>(GetProcAddress(menu, "testValue"));
    const auto info = reinterpret_cast<int (*)(const char*)>(GetProcAddress(menu, "testInfo"));
    const auto press = reinterpret_cast<int (*)(const char*, int)>(GetProcAddress(menu, "testPress"));
    auto choose = [&](const char* label, int v) { std::thread([&] { press(label, v); }).join(); };
    run(800);
    expect(pages() == 1 && rows() == 21 && value("Relationship") == 94 && value("Jason: profile") == -47 && value("Jason: level") == 1,
           "VISE Menu has the page with the scores");
    for (int v = 93; v >= 80; v--) choose("Relationship", v), run(20);
    run(1200);
    expect(g_rel == 80 && g_state == 2 && value("Relationship level") == 2, "the page changes the score, and shows the new level");
    choose("Lucia: level", 3);
    run(1200);
    expect(g_profile[1] == 0 && value("Lucia: profile") == 0 && g_profile[0] == -47.1f, "the page jumps to a level of Lucia only");
    choose("Relationship lock", 1);
    g_rel = 95, g_state = 3;
    run(1500);
    expect(g_rel == 80 && value("Relationship lock") == 1 && value("Relationship") == 80, "the page locks a score");
    choose("Relationship lock", 0);
    g_storyLock = true;
    run(1500);
    expect(info("The story locked the relationship"), "the page tells that the story locked the relationship");
    choose("Relationship", 50);
    run(1200);
    expect(g_rel == 80 && value("Relationship") == 80, "the page leaves the lock of the story alone, and shows the true score");
    g_storyLock = false;
    run(1200);
    choose("Undo: back to the scores at load", 1);
    run(1200);
    expect(g_rel == 100 && std::fabs(g_profile[1] + 50.6f) < 0.001f, "Undo on the page");
    choose("Size", 3), choose("Flash on a change", 0);
    run(600);
    wchar_t w[16];
    GetPrivateProfileStringW(L"HudMeters", L"size", L"", w, 16, (root / "HudMeters/HudMeters.ini").c_str());
    expect(!wcscmp(w, L"huge") && value("Size") == 3, "the page changes a setting, and the mod saves it");
    plugins.unload_all();
    expect(pages() == 0 && rows() == 0, "the page goes away with the plugin");
    core.dispatch(0.016);
    expect(true, "the plugin unloads");
    bridge.detach();
    puts("VISE: passed");
    return 0;
}
