// The part of HudMeters.cpp that runs in the game: ViceHook, the game functions, the save backup and the keys.

// ---- ViceHook exports, found at run time ----------------------------------------------------------

struct VhPad { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static HMODULE g_vh;
static void (*vhRegister)(HMODULE, void (*)());
static void (*vhUnregister)(HMODULE);
static void (*vhWait)(DWORD);
static void (*vhInit)(uint64_t);
static void (*vhPush)(uint64_t);
static uint64_t* (*vhCall)();
static BOOL (*vhExists)(uint64_t);
static void (*vhKeyReg)(KeyHandler);
static void (*vhKeyUnreg)(KeyHandler);
static void (*vhNotify)(const char*);
static void (*vhBlock)(uint32_t);
static BOOL (*vhPad)(VhPad*);
static int (*vhTexture)(const char*);
static int (*vhFont)(const char*, int, BOOL);
template <typename T> static bool bind(T& f, const char* name) {
    f = reinterpret_cast<T>(GetProcAddress(g_vh, name));
    return f != nullptr;
}

static fs::path g_dir;  // <mods>\HudMeters
static State g_s;

static void logf(const char* fmt, ...) {
    FILE* f = _wfopen((g_dir / L"HudMeters.log").c_str(), L"a");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list a;
    va_start(a, fmt);
    vfprintf(f, fmt, a);
    va_end(a);
    fputc('\n', f);
    fclose(f);
}

// ---- Game functions ------------------------------------------------------------------------------
// The names are from github.com/ragetools/vi-natives. docs/SCORES.md tells how each one was checked.

constexpr uint64_t kPlayerPed = 0x6471F11FF69D8A77, kPlayerId = 0x726FFB7950D1EB82, kThreadId = 0x9410969FAAADA3CB,
                   kLoading = 0x6F9A64F38E2B40A7, kFadedOut = 0x20D007B80AB8D37F,
                   kGetProfile = 0xDBC5FD94E329B1B7, kGetLevel = 0x6FD083FFCF8D1155, kGetWarning = 0x8E7E5529D775CC9F,
                   kSetProfile = 0x4FA3A918D3A62600,
                   kGetRel = 0x90E741FD01D39097, kGetRelState = 0x079CC8ACD422F8FD, kRelLocked = 0x7FDE211BF54D8DD8,
                   kRelLocked2 = 0xD91F18C8268DCF73, kRelSetting = 0x3BD829C2732F126A,
                   kPlayerIndex = 0x26A8372BB81C7A4F, kFocusing = 0xF8F71B7DE5AE4019, kTargetting = 0xF06CA07CB9FA3991,
                   kDisableControl = 0xF863094301664992, kExclusive = 0x11D6124E121B891A, kSetRel = 0xE511D254B392363D, kSetRelState = 0x3F29BC097139E9E0;
constexpr uint32_t kId[2] = {0x257E5BAC, 0x2FE5AF54};  // the records of Jason and Lucia

static uint64_t call(uint64_t id, const uint64_t* args = nullptr, int n = 0) {
    __try {
        vhInit(id);
        for (int i = 0; i < n; i++) vhPush(args[i]);
        return vhCall()[0];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
static uint32_t ask32(uint64_t id) { return static_cast<uint32_t>(call(id)); }
static uint32_t ask32(uint64_t id, uint32_t arg) { const uint64_t a = arg; return static_cast<uint32_t>(call(id, &a, 1)); }
static bool askBool(uint64_t id) { return (call(id) & 0xFF) != 0; }
static float asFloat(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
static uint32_t asCell(float f) { uint32_t v; memcpy(&v, &f, 4); return v; }

// False when no story is loaded. The order matters: the record functions need the player manager of the game, and it is
// there when the player has an id. ViceHook stops a function for good after three faults.
static bool readScores(Scores& s) {
    if (askBool(kLoading) || !call(kPlayerPed)) return false;
    const uint32_t id = ask32(kPlayerId);
    if (id != kId[JASON] && id != kId[LUCIA]) return false;
    s.current = id == kId[LUCIA] ? LUCIA : JASON;
    for (int i = 0; i < 2; i++) {
        s.v[i] = asFloat(ask32(kGetProfile, kId[i]));
        // Without a record the game answers 0 and level 6. A real score of 0 has level 7.
        if (!std::isfinite(s.v[i]) || s.v[i] < -101 || s.v[i] > 101 || (s.v[i] == 0 && ask32(kGetLevel, kId[i]) != 7)) return false;
        s.warning[i] = static_cast<int>(ask32(kGetWarning, kId[i]));
    }
    s.v[REL] = asFloat(ask32(kGetRel));
    if (!std::isfinite(s.v[REL]) || s.v[REL] < 0 || s.v[REL] > 100) return false;
    s.locked = askBool(kRelLocked) || askBool(kRelLocked2);
    return true;
}
static void readLimits() {  // the settings where the levels start; the scripts of the game compare the score with them
    const int a = static_cast<int>(ask32(kRelSetting, 0x8D39A637)), b = static_cast<int>(ask32(kRelSetting, 0x7B63028A)),
              c = static_cast<int>(ask32(kRelSetting, 0xF1ACEF1C));
    logf("relationship levels start at %d, %d, %d%s", a, b, c, goodLimits(a, b, c) ? "" : ": not used, the plugin takes 21, 61, 86");
    if (!goodLimits(a, b, c)) return;
    const int start[LEVELS] = {0, a, b, c};
    for (int i = 0; i < LEVELS; i++) g_relScale.start[i] = g_relScale.jump[i] = static_cast<float>(start[i]);
}

// True while the player holds the focus on a person: then the game shows its menu for that person at the bottom right.
// Which of the two functions answers depends on the person, so either one counts.
static bool viseMenuOpen();
static bool personMenu() {
    static const bool known = vhExists(kPlayerIndex) && vhExists(kFocusing) && vhExists(kTargetting);
    if (!known) return false;
    const uint32_t player = ask32(kPlayerIndex);
    const bool focus = (ask32(kFocusing, player) & 0xFF) != 0, target = (ask32(kTargetting, player) & 0xFF) != 0;
    static bool told[2];
    if (focus && !told[0]) told[0] = true, logf("the meters make room: focus");
    if (target && !told[1]) told[1] = true, logf("the meters make room: target");
    return focus || target;
}

// True while the player holds D-pad right, which opens the menu for the partner (Meet Up, Check In, Split Up). The game has
// no known function that tells if this menu is open. A short press, or a combination that opens another mod, does not count.
static Ms g_partnerSince;  // 0: not held
static bool partnerMenu(Ms now) {
    const bool open = g_partnerSince && now >= g_partnerSince + 120 && !g_s.open && !viseMenuOpen();
    static bool told;
    if (open && !told) told = true, logf("the meters make room: partner");
    return open;
}

// A message for the player: a card in the look of the menu, or without that menu a notification of ViceHook.
static void say(const std::string& text, bool warn) {
    if (g_s.tabbed) tabs::say(text, warn);
    else vhNotify(text.c_str());
}

// ---- Save backup ---------------------------------------------------------------------------------

// The saves folder of this game (saves_folder.h), or empty while it is not certain. Then g_savesWhy tells the player what to do.
// After the first find it stays the same: a running game does not change its folder.
static fs::path g_saves;
static std::string g_savesWhy;
static const fs::path& savesFolder() {
    if (!g_saves.empty()) return g_saves;
    wchar_t w[1024] = L"";
    GetPrivateProfileStringW(L"HudMeters", L"saves", L"", w, 1024, (g_dir / L"HudMeters.ini").c_str());
    std::vector<fs::path> places;
    if (*w) {
        fs::path own = w;
        if (!own.has_filename()) own = own.parent_path();
        std::error_code e;
        if (_wcsicmp(own.filename().c_str(), L"saves") || !fs::is_directory(own, e)) {
            g_savesWhy = "The path after \"saves=\" in HudMeters.ini is not a saves folder.";
            return g_saves;
        }
        places = {own};
    } else {
        std::vector<std::wstring> variables;
        if (wchar_t* all = GetEnvironmentStringsW()) {
            for (const wchar_t* v = all; *v; v += wcslen(v) + 1)
                if (const wchar_t* value = wcschr(v + 1, L'=')) variables.push_back(value + 1);
            FreeEnvironmentStringsW(all);
        }
        std::vector<fs::path> roots;
        for (const wchar_t* name : {L"APPDATA", L"LOCALAPPDATA"})
            if (const wchar_t* v = _wgetenv(name); v && *v) roots.push_back(v);
        GetModuleFileNameW(nullptr, w, 1024);
        places = savesPlaces(w, variables, roots);
    }
    FILETIME t[4] = {};
    GetProcessTimes(GetCurrentProcess(), &t[0], &t[1], &t[2], &t[3]);
    const fs::file_time_type start(fs::file_time_type::duration(static_cast<int64_t>(t[0].dwHighDateTime) << 32 | t[0].dwLowDateTime));
    const auto found = writtenSince(places, start);
    if (found.size() == 1) {
        g_saves = found[0];
        logf("saves folder: %s", g_saves.u8string().c_str());
    } else {
        g_savesWhy = found.empty() ? "Save the game by hand first. That save shows the mod which saves to copy."
                                   : "More than one saves folder is in use. Write yours after \"saves=\" in HudMeters.ini.";
    }
    return g_saves;
}
// Copies the saves folder to backups\<time>\saves, and compares the sizes. The file from.txt has the path of the folder.
// ponytail: keeps every backup (about 8 MB each, at most one for each load); the player deletes old ones by hand.
static bool backupSaves(std::string& name) {
    const fs::path from = savesFolder();
    if (from.empty()) return false;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[32];
    snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d_%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    name = stamp;
    try {
        const fs::path to = g_dir / L"backups" / stamp / L"saves";
        fs::create_directories(to.parent_path());
        if (FILE* f = _wfopen((to.parent_path() / L"from.txt").c_str(), L"wb")) fprintf(f, "%s\n", from.u8string().c_str()), fclose(f);
        fs::copy(from, to, fs::copy_options::recursive);
        size_t files = 0;
        for (const auto& e : fs::recursive_directory_iterator(from))
            if (e.is_regular_file()) {
                files++;
                if (fs::file_size(to / fs::relative(e.path(), from)) != e.file_size()) return false;
            }
        return files > 0;
    } catch (const std::exception& e) {
        logf("backup: %s", e.what());
        return false;
    }
}

// ---- Reading and writing the scores --------------------------------------------------------------

static uint32_t g_thread;  // the script thread of the game; a save load starts a new one
static Scores g_first;     // the last reading before the story counts as loaded
static bool g_haveFirst, g_backedUp;
static void holdLocks(Scores& s);

static void show(const Scores& s) {
    const Ms now = GetTickCount64();
    for (int i = 0; i < SCORES; i++) feed(g_s.meter[i], s.v[i], now, static_cast<Ms>(g_s.set.seconds) * 1000);
    if (!(s == g_s.now))
        logf("Jason %.1f, warning %d   Lucia %.1f, warning %d   relationship %.0f%s", s.v[JASON], s.warning[JASON], s.v[LUCIA],
             s.warning[LUCIA], s.v[REL], s.locked ? ", locked" : "");
    g_s.now = s;
}
static void unload() {
    g_s.ok = g_haveFirst = g_backedUp = false;
    g_s.edit = Edit{};
    for (Meter& m : g_s.meter) m = Meter{};
}
// Once per second. A load counts only after two equal readings, because the scores change while the game loads.
static void poll() {
    Scores s;
    const uint32_t thread = ask32(kThreadId);
    if (thread != g_thread) unload(), g_thread = thread;
    if (!readScores(s)) {
        if (g_s.ok) logf("no story loaded");
        return unload();
    }
    if (g_s.ok) return holdLocks(s), show(s);
    if (!g_haveFirst || !(g_first == s)) {
        g_first = s, g_haveFirst = true;
        return;
    }
    g_s.ok = true;
    g_s.load = s;
    memcpy(g_s.hold, s.v, sizeof(s.v));  // a lock holds the scores of this save
    logf("story loaded");
    readLimits();
    show(s);
}

static bool g_canWrite[2];  // profile, relationship: this game has the functions
// Before the first write after a load. False: there is no copy, so nothing can be written, and WHY tells the player the reason.
// If g_saves is empty then, the saves folder is not certain yet, and a later try can work.
static bool backupOnce(std::string& name, std::string& why) {
    if (!g_s.set.backup || g_backedUp) return true;
    if (!backupSaves(name)) {
        why = g_saves.empty() ? g_savesWhy : "The copy of your saves failed. See \"saves\" in the README.";
        logf("no backup, so no change: %s", why.c_str());
        return false;
    }
    g_backedUp = true;
    logf("saves copied to backups\\%s", name.c_str());
    return true;
}
// Gives the score that the game has after the write.
static float writeScore(int i, float v) {
    if (i != REL) {
        const uint64_t a[2] = {kId[i], asCell(v)};
        call(kSetProfile, a, 2);
        return v;
    }
    // As the scripts of the game do it: the score with reason 0 (the usual reason), then the level of the new score.
    // The game keeps the score inside the limits of the story, so read it back first.
    const uint64_t a[2] = {static_cast<uint64_t>(std::lround(v)), 0};
    call(kSetRel, a, 2);
    const float got = asFloat(ask32(kGetRel));
    const uint64_t level = static_cast<uint64_t>(levelOf(g_relScale, got));
    if (ask32(kGetRelState) != level) call(kSetRelState, &level, 1);
    return got;
}
// Once per second: a locked score goes back to its value, before the meters see the change. The story comes first: a
// relationship that the story locked stays, and where the story has a limit, the lock holds the score at that limit.
static void holdLocks(Scores& s) {
    static Ms retry;  // a lock that waits for the saves folder looks again every 5 seconds
    static std::string told;
    std::string name, why;
    for (int i = 0; i < SCORES; i++) {
        if (g_saves.empty() && GetTickCount64() < retry) return;
        if (!g_s.set.lock[i] || g_s.edit.on[i] || !g_canWrite[i == REL]) continue;
        if (frozen(s, i) || std::fabs(s.v[i] - g_s.hold[i]) < 0.05f) continue;
        if (!backupOnce(name, why)) {
            const bool wait = g_saves.empty();
            if (wait) retry = GetTickCount64() + 5000;
            else g_s.set.lock[i] = 0;  // only until the next start
            g_s.status = (wait ? "The lock waits. " : "The lock is off. ") + why;
            if (told != g_s.status) told = g_s.status, say("HUD Meters: " + told, true);
            continue;
        }
        const float got = writeScore(i, g_s.hold[i]);
        logf("lock: %s was %.1f, set to %.1f", i == REL ? "relationship" : kNames[i], s.v[i], got);
        s.v[i] = g_s.hold[i] = got;
    }
}
static void applyEdit() {
    const Edit e = g_s.edit;
    g_s.edit = Edit{};
    Scores before;
    if (!g_s.ok || ask32(kThreadId) != g_thread || !readScores(before)) {
        g_s.status = "The game is loading. Nothing changed.";
        return;
    }
    std::string backup, why;
    if (!backupOnce(backup, why)) {
        g_s.status = "Nothing changed. " + why;
        if (!g_s.open || !g_s.tabbed) say("HUD Meters: " + g_s.status, true);  // the page in VISE Menu does not show the status, the open menu does
        return;
    }
    std::string limit;
    for (int i = 0; i < SCORES; i++) {
        if (!e.on[i] || frozen(before, i)) continue;
        const float v = clampTo(scaleOf(i), e.v[i]);
        if (!g_canWrite[i == REL]) {
            limit = "This game version has no function for this change.";
            continue;
        }
        const float got = g_s.hold[i] = writeScore(i, v);
        if (std::fabs(got - v) > 0.6f) limit = "The story keeps the relationship at " + number(got, false) + " for now.";
        logf("menu: %s was %.1f, asked for %.1f", i == REL ? "relationship" : kNames[i], before.v[i], v);
    }
    g_s.status = !limit.empty() ? limit : !backup.empty() ? "Changed. Your saves were copied first: backup " + backup + "." : "";
    Scores after;
    if (readScores(after)) show(after);
}

// ---- Keys ----------------------------------------------------------------------------------------

struct Press { Key key; bool held; };
static std::vector<Press> g_keys;  // script thread only
struct RawKey { DWORD key; bool up; };
static SRWLOCK g_rawLock = SRWLOCK_INIT;  // ViceHook calls the key handler on the script thread, but VISE on another one
static std::vector<RawKey> g_raw;
static Key g_heldKey = K_NONE;     // the key that is down, with its first press and its next repeat
static Ms g_heldSince, g_repeatAt;

static void keyDown(Key k) {
    if (k == K_NONE || (k != K_TOGGLE && !g_s.open)) return;
    g_keys.push_back({k, false});
    if (k != K_UP && k != K_DOWN && k != K_LEFT && k != K_RIGHT) return;
    g_heldKey = k;
    g_heldSince = GetTickCount64();
    g_repeatAt = g_heldSince + 350;
}
static void keyUp(Key k) {
    if (k == g_heldKey) g_heldKey = K_NONE;
}
static void keyHandler(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if ((key >= 0xC3 && key <= 0xDA) || (wasDown && !isUp)) return;  // controller buttons also come here; readPad has them
    AcquireSRWLockExclusive(&g_rawLock);
    if (g_raw.size() < 64) g_raw.push_back({key, isUp != 0});
    ReleaseSRWLockExclusive(&g_rawLock);
}
static void takeKey(DWORD key, bool isUp) {
    const Key k = g_s.set.key && key == static_cast<DWORD>(g_s.set.key) ? K_TOGGLE : key == VK_UP ? K_UP : key == VK_DOWN ? K_DOWN
                  : key == VK_LEFT ? K_LEFT : key == VK_RIGHT ? K_RIGHT : key == VK_RETURN ? K_OK : key == VK_BACK ? K_BACK
                  : key == 'Q' ? K_PREV : key == 'E' ? K_NEXT : key == VK_ESCAPE && g_s.tabbed ? K_BACK : K_NONE;
    g_s.pad = false;
    if (isUp) keyUp(k);
    else keyDown(k);
}
static void readPad() {
    static const struct { unsigned bit; Key key; } map[] = {{0x0001, K_UP}, {0x0002, K_DOWN}, {0x0004, K_LEFT},
                                                            {0x0008, K_RIGHT}, {0x1000, K_OK}, {0x2000, K_BACK}};
    static unsigned prev = 0;
    VhPad p{};
    if (!vhPad || !vhPad(&p)) return;
    const unsigned cur = p.buttons, down = cur & ~prev, up = prev & ~cur, combo = g_s.set.pad;
    prev = cur;
    if (!(cur & 0x0008)) g_partnerSince = 0;
    else if ((down & 0x0008) && !(cur & 0x0300)) g_partnerSince = GetTickCount64();  // without LB or RB
    if (down) g_s.pad = true;
    // LB and RB change the tab when they go up, and only alone: RB + left stick closes this menu, and other mods have combinations too.
    static unsigned bumper = 0;
    if (down) bumper = cur == 0x0100 || cur == 0x0200 ? cur : 0;
    if (bumper && (up & bumper)) keyDown(bumper == 0x0100 ? K_PREV : K_NEXT), g_heldKey = K_NONE, bumper = 0;
    if (combo && (cur & combo) == combo && (down & combo)) return keyDown(K_TOGGLE);
    for (const auto& m : map) {
        if ((down & m.bit) && !(g_s.tabbed && (cur & 0x0300))) keyDown(m.key);  // RB + D-pad right opens another menu
        if (up & m.bit) keyUp(m.key);
    }
}
static void readKeys() {
    std::vector<RawKey> raw;
    AcquireSRWLockExclusive(&g_rawLock);
    raw.swap(g_raw);
    ReleaseSRWLockExclusive(&g_rawLock);
    for (const RawKey& r : raw) takeKey(r.key, r.up);
    readPad();
    const Ms now = GetTickCount64();
    if (!g_s.open) g_heldKey = K_NONE;
    if (g_heldKey != K_NONE && now >= g_repeatAt) {
        g_keys.push_back({g_heldKey, true});
        g_repeatAt = now + repeatDelay(now - g_heldSince);
    }
    std::vector<Press> keys;
    keys.swap(g_keys);
    for (const Press& p : keys) {
        if (p.key == K_TOGGLE || p.key == K_BACK) {
            g_s.open = p.key == K_TOGGLE && !g_s.open;
            if (g_s.open) g_s.who = g_s.now.current;
            g_s.status.clear();
            continue;
        }
        if (!g_s.open) continue;
        g_s.status.clear();
        if (menuKey(g_s, p.key, p.held, now)) saveSettings(g_dir / L"HudMeters.ini", g_s.set);
    }
    if (g_s.edit.any() && now >= g_s.edit.at + 400) applyEdit();
}

#include "vise_page.inc"

// ---- Script --------------------------------------------------------------------------------------

// The icons of the game, if the player made them (icons), or our own (icons-default). Without both: a white line.
static void loadIcons() {
    int count = 0;
    for (int i = 0; vhImage && i < ICONS; i++) {
        fs::path file = g_dir / L"icons" / (std::string(kIconFile[i]) + ".png");
        if (!fs::exists(file)) file = g_dir / L"icons-default" / file.filename();
        if (fs::exists(file) && (g_icon[i] = vhTexture(file.u8string().c_str())) >= 0) count++;
    }
    logf("%d of %d icons", count, ICONS);
}
// The menu with tabs, if this ViceHook can draw it. Our own fonts need ViceHook 0.15; before that, a font of Windows.
static void loadMenu() {
    g_s.tabbed = !g_simpleFont && vhPoly && vhTextFont && (vhWidthFont || vhWidth);
    bool own = g_s.tabbed && vhFont && vhWidthFont;
    auto load = [](int i) { return (g_font[i] = vhFont((g_dir / L"fonts" / kFontFile[i]).u8string().c_str(), 0, FALSE)) >= 0; };
    for (int i = 0; own && i < MENU_FACES; i++) own = load(i);
    for (int i = MENU_FACES; own && i < FACES; i++)  // without its file, a level has the font of the menu
        if (!load(i)) logf("no font %s", kFontFile[i]);
    if (!own) std::fill(g_font, g_font + FACES, -1);
    if (g_s.tabbed) {  // the places of the cards, for all mods in this game. The memory stays until the game ends.
        const std::wstring name = L"Local\\ViceCityModCards." + std::to_wstring(GetCurrentProcessId());
        const HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(tabs::CardPlace) * tabs::kPlaces, name.c_str());
        if (void* p = map ? MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(tabs::CardPlace) * tabs::kPlaces) : nullptr) tabs::g_places = static_cast<tabs::CardPlace*>(p);
    }
    logf("menu: %s", !g_s.tabbed ? "plain (ViceHook before 0.11, or VISE)" : own ? "tabs" : "tabs, with a font of Windows");
}
// ViceHook keeps the keyboard, the D-pad, A, B and the mouse buttons from the game, but not LB and RB.
static constexpr uint32_t joaat(const char* t) {
    uint32_t h = 0;
    for (; *t; ++t) h += static_cast<uint32_t>(*t >= 'A' && *t <= 'Z' ? *t + 32 : *t), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11, h += h << 15;
    return h;
}
static void blockBumpers() {
    // The names come from older games of this kind. The game ignores a name that it does not have.
    static constexpr uint32_t controls[] = {joaat("INPUT_SELECT_WEAPON"), joaat("INPUT_OPEN_WHEEL_MENU"), joaat("INPUT_NEXT_WEAPON"), joaat("INPUT_PREV_WEAPON"),
                                            joaat("INPUT_SELECT_NEXT_WEAPON"), joaat("INPUT_SELECT_PREV_WEAPON"), joaat("INPUT_COVER"), joaat("INPUT_COVER_TRANSITION"),
                                            joaat("INPUT_VEH_HANDBRAKE"), joaat("INPUT_VEH_HANDBRAKE_ALT"),
                                            joaat("INPUT_VEH_SELECT_NEXT_WEAPON"), joaat("INPUT_VEH_SELECT_PREV_WEAPON"), joaat("INPUT_VEH_AIM")};
    // Group 0 alone did not stop the cover in the game. This way comes from Mission Replay.
    static const bool known = vhExists(kDisableControl) != 0, exclusive = vhExists(kExclusive) != 0;
    for (const uint32_t c : {joaat("INPUT_FRONTEND_LB"), joaat("INPUT_FRONTEND_RB")}) {
        const uint64_t args[] = {0, c};
        if (exclusive) call(kExclusive, args, 2);
    }
    for (const uint32_t c : controls)
        for (uint64_t group = 0; group < 3; group++) {
            const uint64_t args[] = {group, c, 1};
            if (known) call(kDisableControl, args, 3);
        }
}
static void windowSize() {
    RECT c{};
    if (GetClientRect(GetForegroundWindow(), &c) && c.right > 0 && c.bottom > 0) g_w = static_cast<float>(c.right), g_h = static_cast<float>(c.bottom);
}
static void scriptMain() {
    g_s.set = loadSettings(g_dir / L"HudMeters.ini");
    vhKeyReg(keyHandler);
    logf("loaded, version %s, in %s", kVersion, g_simpleFont ? "VISE" : "ViceHook");
    loadIcons();
    loadMenu();
    Motion motion;
    bool canRead = true;
    for (uint64_t id : {kPlayerPed, kPlayerId, kThreadId, kLoading, kGetProfile, kGetLevel, kGetWarning, kGetRel, kGetRelState,
                        kRelLocked, kRelLocked2, kRelSetting})
        if (!vhExists(id)) canRead = false, logf("this game has no function %016llX", static_cast<unsigned long long>(id));
    g_canWrite[0] = vhExists(kSetProfile) != 0;
    g_canWrite[1] = vhExists(kSetRel) && vhExists(kSetRelState);
    const bool canFade = vhExists(kFadedOut) != 0;
    say(canRead ? "HUD Meters on" : "HUD Meters: this game version is not supported", !canRead);
    while (!canRead) {
        vhWait(tabs::g_cards.empty() ? 60000 : 0);
        windowSize();
        tabs::drawCards(GetTickCount64());
    }
    Ms next = 0, nextRoom = 0;
    bool dark = false;  // the screen is black: no meters
    for (;;) {
        vhWait(0);
        if (const Ms now = GetTickCount64(); now >= next) {
            poll();
            dark = canFade && askBool(kFadedOut);
            next = now + 1000;
        }
        if (const Ms now = GetTickCount64(); now >= nextRoom) {  // ten times per second
            const bool here = g_s.ok && g_s.set.position == BOTTOM_RIGHT;
            makeRoom(g_s.room, here && partnerMenu(now) ? kPartnerRoom : here && personMenu() ? kPersonRoom : 0, now);
            nextRoom = now + 100;
        }
        if (visePage(GetTickCount64())) saveSettings(g_dir / L"HudMeters.ini", g_s.set);
        readKeys();
        static Ms closed = 0;  // a moment longer, so that Esc or B does not also do something in the game
        if (g_s.open) closed = GetTickCount64() + 300;
        if (GetTickCount64() < closed) vhBlock(g_s.tabbed ? 7 : 3);  // the keyboard, the pad's d-pad, A and B, and for the large menu the mouse buttons
        if (g_s.open && g_s.tabbed) blockBumpers();
        windowSize();
        if (!dark && !(g_s.open && g_s.tabbed)) drawMeters(g_s, GetTickCount64());  // the large menu shows them itself
        if (g_s.tabbed) tabs::draw(g_s, motion, GetTickCount64()), tabs::drawCards(GetTickCount64());
        else if (g_s.open) drawMenu(g_s);
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID processEnds) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_vh = GetModuleHandleW(L"ViceHook.dll");
        if (!g_vh) return TRUE;
        const bool ok = bind(vhRegister, "scriptRegister") & bind(vhUnregister, "scriptUnregister") & bind(vhWait, "scriptWait") &
                        bind(vhInit, "nativeInit") & bind(vhPush, "nativePush64") & bind(vhCall, "nativeCall") &
                        bind(vhExists, "nativeExists") & bind(vhKeyReg, "keyboardHandlerRegister") &
                        bind(vhKeyUnreg, "keyboardHandlerUnregister") & bind(vhNotify, "showNotification") &
                        bind(vhBlock, "blockGameInput") & bind(vhRect, "drawRect") & bind(vhText, "drawText");
        bind(vhPad, "getPadState");
        bind(vhPoly, "drawPoly"), bind(vhTextFont, "drawTextFont"), bind(vhWidth, "getTextWidth"), bind(vhWidthFont, "getTextWidthFont"), bind(vhFont, "createFont");
        if (!bind(vhTexture, "createTexture") || !bind(vhImage, "drawImage")) vhImage = nullptr;
        // VISE brings its own ViceHook.dll. It cannot draw pictures (0.5.0), and it has a small font.
        if (GetProcAddress(g_vh, "vise_compat_vicehook_get_stats")) vhImage = nullptr, g_simpleFont = true;
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(g_vh, path, MAX_PATH);  // the plugin itself runs from a copy in %TEMP%
        g_dir = fs::path(path).parent_path() / L"HudMeters";
        CreateDirectoryW(g_dir.c_str(), nullptr);
        if (!ok) {
            logf("ViceHook 0.6.0 or later is needed");
            return TRUE;
        }
        vhRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH && vhUnregister && !processEnds) {
        vmRemove();  // VISE Menu must not call into a plugin that is gone
        if (vhKeyUnreg) vhKeyUnreg(keyHandler);
        vhUnregister(module);
    }
    return TRUE;
}
