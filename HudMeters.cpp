// HudMeters: a ViceHook plugin that shows and changes the two hidden scores of the story: the criminal profile of
// Jason and Lucia, and their relationship.
//
// It reads the scores once per second. It writes only when the player uses the menu, with the functions that the game's
// own scripts use for this (docs/SCORES.md), and makes a backup of the saves before the first change.
// Build and self-check: build.cmd. License: GPL-3.0-or-later. Parts of other projects: THIRD_PARTY.md.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <map>
#include <tuple>
#include <vector>
#include "saves_folder.h"

namespace fs = std::filesystem;
using Ms = unsigned long long;
static const char* const kVersion = "1.3.0";

// ---- Levels --------------------------------------------------------------------------------------

constexpr int LEVELS = 4;
struct Scale {
    const char* title;
    float lo, hi;
    float start[LEVELS];  // the score where each level begins, from the lowest level to the highest
    bool above;           // true: a level begins just above its start score, false: at it
    float jump[LEVELS];   // the score that the game's own scripts set for each level
    const char* name[LEVELS];
    uint32_t color[LEVELS];
};
static const Scale kProfile{"CRIMINAL PROFILE", -100, 10, {-100, -71, -41, -11}, true, {-85, -55, -25, 0},
                            {"Psychopathic", "Violent", "Hardened", "Professional"},
                            {0x8E8FBCFF, 0xAA5DD4FF, 0xFFC289FF, 0xFFDE98FF}};
// The plugin reads the limits from the game again at each load (readLimits).
static Scale g_relScale{"RELATIONSHIP", 0, 100, {0, 21, 61, 86}, false, {0, 21, 61, 86},
                        {"Running on Empty", "Partners in Crime", "Crazy in Love", "Hot Together"},
                        {0x7FA3D9FF, 0xB58CF0FF, 0xFF7FB8FF, 0xFF3C96FF}};

static int levelOf(const Scale& s, float v) {
    int level = 0;
    for (int i = 1; i < LEVELS; i++)
        if (s.above ? v > s.start[i] : v >= s.start[i]) level = i;
    return level;
}
static float clampTo(const Scale& s, float v) { return std::min(s.hi, std::max(s.lo, v)); }
static float fraction(const Scale& s, float v) { return (clampTo(s, v) - s.lo) / (s.hi - s.lo); }
// One point up or down, to a whole number: -47.1 gives -47 and -48.
static float stepScore(const Scale& s, float v, int dir) { return clampTo(s, dir > 0 ? std::floor(v + 0.001f) + 1 : std::ceil(v - 0.001f) - 1); }
static float stepLevel(const Scale& s, float v, int dir) {
    const int to = levelOf(s, v) + dir;
    return to < 0 || to >= LEVELS ? v : s.jump[to];
}
static bool goodLimits(int a, int b, int c) { return 0 < a && a < b && b < c && c < 100; }

// "+3", "-5", "+1.1": a real minus sign, because it is as wide as the plus.
static std::string number(float v, bool sign) {
    const float r = std::round(v * 10) / 10;
    const bool whole = !sign || std::fabs(r - std::round(r)) < 0.05f;
    char b[32];
    snprintf(b, sizeof(b), whole ? "%.0f" : "%.1f", std::fabs(whole ? std::round(v) : r));
    const bool zero = !strcmp(b, "0");
    return (zero ? "" : v < 0 ? "\xE2\x88\x92" : sign ? "+" : "") + std::string(b);
}

// ---- Settings ------------------------------------------------------------------------------------

enum Mode { OFF, ON, DYNAMIC, MODES };
enum Corner { TOP_LEFT, TOP_CENTER, TOP_RIGHT, BOTTOM_LEFT, BOTTOM_RIGHT, CORNERS };
constexpr int SIZES = 4;
static const char* const kModes[MODES] = {"off", "on", "dynamic"};
static const char* const kCorners[CORNERS] = {"top left", "top center", "top right", "bottom left", "bottom right"};
static const char* const kSizes[SIZES] = {"small", "medium", "large", "huge"};
constexpr float kScale[SIZES] = {0.8f, 1.0f, 1.25f, 1.6f};
constexpr int GLASS = 8;
static const char* const kGlass[GLASS] = {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%"};
static const char* const kArrows[2] = {"white", "colored"};
static const char* const kWho[2] = {"current", "both"};
struct Settings {
    int profile = DYNAMIC, relationship = DYNAMIC, characters = 0, position = BOTTOM_RIGHT, size = 1, flash = 1, ruler = 1, glass = 2, arrows = 0, seconds = 6;
    int key = VK_F12;
    unsigned pad = 0x0200 | 0x0040;  // RB + left stick click
    bool backup = true;
    int lock[3] = {};  // Jason, Lucia, relationship: 1 holds the score
};

static std::string trim(std::string s) {
    s = s.substr(0, s.find(';'));
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t\r\n");
    s = a == std::string::npos ? "" : s.substr(a, b - a + 1);
    for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
// The place of TEXT in NAMES, or OTHER.
static int pick(const std::string& text, const char* const* names, int count, int other) {
    for (int i = 0; i < count; i++)
        if (trim(text) == names[i]) return i;
    return other;
}
// "F12", "K", "5", "home" or a key code such as 0x7B. 0: no key. A text that is not known gives OTHER.
static const struct { const char* name; int key; } kKeyNames[] = {
    {"none", 0}, {"home", VK_HOME}, {"end", VK_END}, {"insert", VK_INSERT}, {"delete", VK_DELETE},
    {"pageup", VK_PRIOR}, {"pagedown", VK_NEXT}, {"pause", VK_PAUSE}};
static int keyOf(const std::string& text, int other) {
    const std::string s = trim(text);
    for (const auto& n : kKeyNames)
        if (s == n.name) return n.key;
    if (s.size() == 1 && isalnum(static_cast<unsigned char>(s[0]))) return toupper(static_cast<unsigned char>(s[0]));
    char* end = nullptr;
    if (s.size() >= 2 && s[0] == 'f') {
        const long n = strtol(s.c_str() + 1, &end, 10);
        if (!*end && n >= 1 && n <= 24) return VK_F1 + static_cast<int>(n) - 1;
    }
    if (s.rfind("0x", 0) == 0) {
        const long n = strtol(s.c_str(), &end, 16);
        if (!*end && n > 0 && n < 256) return static_cast<int>(n);
    }
    return other;
}
// "RB+LS": the buttons to press together. 0: none.
static const struct { const char* name; unsigned bit; } kPadNames[] = {
    {"lb", 0x0100}, {"rb", 0x0200}, {"ls", 0x0040}, {"rs", 0x0080}, {"up", 0x0001}, {"down", 0x0002}, {"left", 0x0004}, {"right", 0x0008},
    {"menu", 0x0010}, {"view", 0x0020}, {"a", 0x1000}, {"b", 0x2000}, {"x", 0x4000}, {"y", 0x8000}};
static unsigned padOf(const std::string& text, unsigned other) {
    std::string s = trim(text);
    if (s == "none") return 0;
    unsigned bits = 0;
    while (!s.empty()) {
        const size_t plus = s.find('+');
        const std::string part = trim(s.substr(0, plus));
        unsigned bit = 0;
        for (const auto& n : kPadNames)
            if (part == n.name) bit = n.bit;
        if (!bit) return other;
        bits |= bit;
        s = plus == std::string::npos ? "" : s.substr(plus + 1);
    }
    return bits ? bits : other;
}
// The way back, for the menu. "": none.
static std::string keyName(int key) {
    for (const auto& n : kKeyNames)
        if (key == n.key) return key ? n.name : "";
    if (key >= VK_F1 && key <= VK_F24) return "F" + std::to_string(key - VK_F1 + 1);
    if (key < 128 && isalnum(key)) return std::string(1, static_cast<char>(key));
    char b[8];
    snprintf(b, sizeof(b), "0x%02X", static_cast<unsigned>(key) & 0xFF);
    return b;
}
static std::string padName(unsigned pad) {
    std::string s;
    for (const auto& n : kPadNames)
        if (pad & n.bit) s += (s.empty() ? "" : " + ") + std::string(n.name);
    return s;
}

static const char kIniText[] =
    "; HUD Meters. The menu of the mod writes these settings, except seconds, key, pad, backup and saves.\r\n"
    "[HudMeters]\r\n"
    "; on: always on the screen. dynamic: only for a few seconds when the score changes. off: never.\r\n"
    "profile=dynamic\r\nrelationship=dynamic\r\n"
    "; current: the profile of the character you play. both: Jason and Lucia.\r\n"
    "characters=current\r\n"
    "; top left, top center, top right, bottom left, bottom right\r\n"
    "position=bottom right\r\n"
    "; small, medium, large, huge\r\n"
    "size=medium\r\n"
    "; on: the bar flashes green when the score goes up, and red when it goes down. off: no flash\r\n"
    "flash=on\r\n"
    "; on, off: the notches on the bars, one for each point\r\n"
    "ruler=on\r\n"
    "; how much of the game you see through a meter: 0%, 10%, 20% and so on, up to 70%\r\n"
    "transparency=20%\r\n"
    "; white, colored: the arrows next to a change. Colored is green for up and red for down\r\n"
    "arrows=white\r\n"
    "; on: the mod holds this score, and the game cannot change it\r\n"
    "lock jason=off\r\nlock lucia=off\r\nlock relationship=off\r\n"
    "; how long a dynamic meter stays, 2 to 30\r\n"
    "seconds=6\r\n"
    "; the key for the menu: F1 to F24, a letter, a number, home, end, or a key code such as 0x7B. none: no key\r\n"
    "key=F12\r\n"
    "; the controller buttons for the menu, pressed together: A B X Y LB RB LS RS VIEW MENU UP DOWN LEFT RIGHT. none: no buttons\r\n"
    "pad=RB+LS\r\n"
    "; 1: back up the saves before the first change of a score. 0: no backup\r\n"
    "backup=1\r\n"
    "; your saves folder (its name is saves), only if the mod cannot find it\r\n"
    "saves=\r\n";

static std::string iniGet(const fs::path& ini, const wchar_t* name) {
    wchar_t w[128];
    GetPrivateProfileStringW(L"HudMeters", name, L"", w, 128, ini.c_str());
    std::string s;
    for (const wchar_t* c = w; *c; c++) s += *c < 128 ? static_cast<char>(*c) : '?';
    return s;
}
static const wchar_t* const kLockName[3] = {L"lock jason", L"lock lucia", L"lock relationship"};
static Settings loadSettings(const fs::path& ini) {
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES)
        if (FILE* f = _wfopen(ini.c_str(), L"wb")) fwrite(kIniText, 1, sizeof(kIniText) - 1, f), fclose(f);
    Settings s;
    s.profile = pick(iniGet(ini, L"profile"), kModes, MODES, s.profile);
    s.relationship = pick(iniGet(ini, L"relationship"), kModes, MODES, s.relationship);
    s.characters = pick(iniGet(ini, L"characters"), kWho, 2, s.characters);
    s.position = pick(iniGet(ini, L"position"), kCorners, CORNERS, s.position);
    s.size = pick(iniGet(ini, L"size"), kSizes, SIZES, s.size);
    for (int i = 0; i < 3; i++) s.lock[i] = pick(iniGet(ini, kLockName[i]), kModes, 2, 0);
    s.flash = pick(iniGet(ini, L"flash"), kModes, 2, s.flash);
    s.ruler = pick(iniGet(ini, L"ruler"), kModes, 2, s.ruler);
    s.glass = pick(iniGet(ini, L"transparency"), kGlass, GLASS, s.glass);
    s.arrows = pick(iniGet(ini, L"arrows"), kArrows, 2, s.arrows);
    if (const int n = atoi(iniGet(ini, L"seconds").c_str()); n > 0) s.seconds = std::min(30, std::max(2, n));
    s.key = keyOf(iniGet(ini, L"key"), s.key);
    s.pad = padOf(iniGet(ini, L"pad"), s.pad);
    s.backup = trim(iniGet(ini, L"backup")) != "0";
    return s;
}
static void saveSettings(const fs::path& ini, const Settings& s) {
    auto put = [&](const wchar_t* name, const std::string& v) {
        WritePrivateProfileStringW(L"HudMeters", name, std::wstring(v.begin(), v.end()).c_str(), ini.c_str());
    };
    put(L"profile", kModes[s.profile]);
    put(L"relationship", kModes[s.relationship]);
    put(L"characters", kWho[s.characters]);
    put(L"position", kCorners[s.position]);
    put(L"size", kSizes[s.size]);
    put(L"flash", kModes[s.flash]);
    put(L"ruler", kModes[s.ruler]);
    put(L"transparency", kGlass[s.glass]);
    put(L"arrows", kArrows[s.arrows]);
    for (int i = 0; i < 3; i++) put(kLockName[i], kModes[s.lock[i]]);
}

// ---- Scores --------------------------------------------------------------------------------------

enum Which { JASON, LUCIA, REL, SCORES };
struct Scores {
    float v[SCORES] = {};
    int warning[2] = {};   // 1 and 2: warnings below the lowest level, 3: Irredeemable
    int current = JASON;   // the character that the player plays
    bool locked = false;   // the story locked the relationship
    bool operator==(const Scores& o) const {
        return !memcmp(v, o.v, sizeof(v)) && !memcmp(warning, o.warning, sizeof(warning)) && current == o.current && locked == o.locked;
    }
};
static const Scale& scaleOf(int which) { return which == REL ? g_relScale : kProfile; }
static const char* const kNames[2] = {"Jason", "Lucia"};
static bool frozen(const Scores& s, int which) { return which == REL ? s.locked : s.warning[which] >= 3; }
static std::string levelName(const Scores& s, int which, float v) {
    return which != REL && s.warning[which] >= 3 ? "Irredeemable" : scaleOf(which).name[levelOf(scaleOf(which), v)];
}

// One gauge on the screen: it remembers its last change.
constexpr Ms kGlide = 700, kFadeIn = 180, kFadeOut = 500;
struct Meter {
    bool known = false;
    float value = 0, from = 0, delta = 0;
    Ms changedAt = 0, appeared = 0, until = 0;
};
static float shownValue(const Meter& m, Ms now) {
    if (now >= m.changedAt + kGlide) return m.value;
    const float left = 1 - static_cast<float>(now - m.changedAt) / kGlide;
    return m.value + (m.from - m.value) * left * left * left;
}
// A new reading. The first one after a load only sets the value. Changes that come close together add up.
static void feed(Meter& m, float v, Ms now, Ms hold) {
    if (!m.known) {
        m = Meter{};
        m.known = true, m.value = m.from = v;
        return;
    }
    if (std::fabs(v - m.value) < 0.05f) return;
    const bool visible = now < m.until;
    m.from = shownValue(m, now);
    m.delta = (visible ? m.delta : 0) + v - m.value;
    if (!visible) m.appeared = now;
    m.value = v;
    m.changedAt = now;
    m.until = now + hold;
}
// The flash after a change: three soft pulses, 0 to 1. Slower than two per second, so that it is easy on the eyes.
constexpr Ms kPulse = 600, kFlash = 3 * kPulse;
static float flashOf(const Meter& m, Ms now) {
    if (m.value == m.from || now >= m.changedAt + kFlash) return 0;
    const float wave = std::sin(3.14159265f * static_cast<float>(now - m.changedAt) / kPulse);
    return wave * wave;
}
static float opacity(const Meter& m, int mode, Ms now, bool preview) {
    if (!m.known || mode == OFF) return 0;
    if (mode == ON || preview) return 1;
    if (now >= m.until) return 0;
    return std::min({1.0f, static_cast<float>(now - m.appeared + 16) / kFadeIn, static_cast<float>(m.until - now) / kFadeOut});
}

// Room for a menu that the game opens at the bottom right: the meters slide up at once, and slide down a moment after it
// closed. The heights are in lines of a 1080 screen: the menu for the partner has two faces and up to four lines of text.
constexpr Ms kSlide = 220, kSlideWait = 350;
constexpr float kPersonRoom = 120, kPartnerRoom = 210;
struct Room {
    float to = 0, from = 0;  // where the slide ends and where it began; 0 is low
    Ms at = 0, needed = 0;   // the start of the slide, and the last time that the game menu was there
};
static float lift(const Room& r, Ms now) {
    if (now >= r.at + kSlide) return r.to;
    const float left = 1 - static_cast<float>(now - r.at) / kSlide;
    return r.to + (r.from - r.to) * left * left * left;
}
static void makeRoom(Room& r, float height, Ms now) {
    if (height > 0) r.needed = now;
    if (height == r.to || (height <= 0 && now < r.needed + kSlideWait)) return;
    r.from = lift(r, now);
    r.to = height;
    r.at = now;
}

// ---- Menu ----------------------------------------------------------------------------------------

enum Row { R_WHO, R_PROFILE, R_PROFILE_LEVEL, R_PROFILE_LOCK, R_REL, R_REL_LEVEL, R_REL_LOCK, R_UNDO, R_M_PROFILE, R_M_REL, R_M_WHO, R_POSITION, R_SIZE, R_FLASH, R_RULER, R_GLASS, R_ARROWS, ROWS };
constexpr int PLAIN_ROWS = R_ARROWS;  // the plain meters have no arrows
enum Key { K_NONE, K_TOGGLE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_PREV, K_NEXT };
// The menu with tabs (menu.inc) shows a part of the rows on each page. The plain menu shows all of them, except the arrows.
enum Tab { TAB_PROFILE, TAB_REL, TAB_METERS, TAB_ABOUT, TABS };
struct RowList { int first, n, undo; };  // undo: 1 if R_UNDO comes after them
static RowList rowsOf(int tab) {
    static const RowList all[TABS] = {{R_WHO, 4, 1}, {R_REL, 3, 1}, {R_M_PROFILE, 9, 0}, {ROWS, 0, 0}};
    return all[tab];
}
// The scores that the player asked for. The plugin writes them a moment after the last press, so a held key is one write.
struct Edit {
    bool on[SCORES] = {};
    float v[SCORES] = {};
    Ms at = 0;
    bool any() const { return on[0] || on[1] || on[2]; }
};
struct Motion {  // the slides in the menu with tabs
    Ms at = 0;
    int tab = -1;
    float open = 0, page = 1, sel = -1, tabAt = -1, knob[9] = {};
};
struct State {
    bool ok = false;           // a story is loaded and the scores are readable
    Scores now, load;          // the current scores, and those when the save was loaded
    float hold[SCORES] = {};   // the scores that a lock holds
    Edit edit;
    Meter meter[SCORES];
    Room room;
    Settings set;
    bool open = false;
    int row = R_PROFILE, who = JASON;
    bool tabbed = false, pad = false;  // the menu with tabs; the last key came from the controller
    int tab = TAB_PROFILE;
    std::string status;
};
static float wanted(const State& s, int which) { return s.edit.on[which] ? s.edit.v[which] : s.now.v[which]; }
static int scoreOfRow(const State& s, int row) {
    return row >= R_PROFILE && row <= R_PROFILE_LOCK ? s.who : row >= R_REL && row <= R_REL_LOCK ? static_cast<int>(REL) : -1;
}
static const char* frozenText(int which) { return which == REL ? "The story locked the relationship. The mod leaves it as it is." : "This profile is Irredeemable. The mod leaves it as it is."; }
static void ask(State& s, int which, float v, Ms now) {
    if (std::fabs(v - s.now.v[which]) < 0.05f) s.edit.on[which] = false;
    else s.edit.on[which] = true, s.edit.v[which] = v;
    s.edit.at = now;
}
// A key in the open menu. True when a setting changed.
static bool menuKey(State& s, Key k, bool held, Ms now) {
    if (k == K_PREV || k == K_NEXT) {
        if (!s.tabbed || held) return false;
        s.tab = (s.tab + (k == K_PREV ? TABS - 1 : 1)) % TABS;
        s.row = rowsOf(s.tab).first;
        return false;
    }
    if (s.tabbed && (k == K_UP || k == K_DOWN)) {
        const RowList r = rowsOf(s.tab);
        const int count = r.n + r.undo, to = (s.row == R_UNDO ? r.n : s.row - r.first) + (k == K_UP ? -1 : 1);
        if (!count || (held && (to < 0 || to >= count))) return false;
        const int at = (to + count) % count;
        s.row = at == r.n ? static_cast<int>(R_UNDO) : r.first + at;
        return false;
    }
    if (k == K_UP || k == K_DOWN) {
        const int to = s.row + (k == K_UP ? -1 : 1);
        if (to >= 0 && to < PLAIN_ROWS) s.row = to;
        else if (!held) s.row = (to + PLAIN_ROWS) % PLAIN_ROWS;
        return false;
    }
    const int dir = k == K_LEFT ? -1 : k == K_RIGHT || k == K_OK ? 1 : 0;
    if (!dir) return false;
    const int which = scoreOfRow(s, s.row);
    if (which >= 0 || s.row == R_UNDO) {
        if (!s.ok) return s.status = "Load your story first.", false;
        if (s.row == R_UNDO) {
            if (held || k != K_OK) return false;
            bool any = false;
            for (int i = 0; i < SCORES; i++)
                if (!frozen(s.now, i)) ask(s, i, s.load.v[i], now), any |= s.edit.on[i];
            s.status = any ? "" : "Nothing to undo: the scores are as they were at load.";
            return false;
        }
        if (frozen(s.now, which)) return s.status = frozenText(which), false;
        if (s.row == R_PROFILE_LOCK || s.row == R_REL_LOCK) {
            if (held) return false;
            s.set.lock[which] ^= 1;
            s.hold[which] = s.now.v[which];  // a change that is still on its way moves the hold when it is written
            return true;
        }
        const bool level = s.row == R_PROFILE_LEVEL || s.row == R_REL_LEVEL;
        if (k == K_OK || (level && held)) return false;  // only Left and Right change a score
        ask(s, which, (level ? stepLevel : stepScore)(scaleOf(which), wanted(s, which), dir), now);
        return false;
    }
    if (held) return false;
    auto turn = [&](int& v, int count) { v = (v + dir + count) % count; };
    switch (s.row) {
        case R_WHO: turn(s.who, 2); return false;
        case R_M_PROFILE: turn(s.set.profile, MODES); return true;
        case R_M_REL: turn(s.set.relationship, MODES); return true;
        case R_M_WHO: turn(s.set.characters, 2); return true;
        case R_POSITION: turn(s.set.position, CORNERS); return true;
        case R_SIZE: turn(s.set.size, SIZES); return true;
        case R_FLASH: turn(s.set.flash, 2); return true;
        case R_RULER: turn(s.set.ruler, 2); return true;
        case R_GLASS: turn(s.set.glass, GLASS); return true;
        case R_ARROWS: turn(s.set.arrows, 2); return true;
    }
    return false;
}
static Ms repeatDelay(Ms held) { return held < 1200 ? 90 : 35; }

// TEXT in lines of at most WIDTH bytes, cut at spaces.
static std::vector<std::string> wrapText(std::string text, size_t width) {
    std::vector<std::string> out;
    while (text.size() > width) {
        size_t cut = text.rfind(' ', width);
        if (cut == std::string::npos || !cut) cut = width;
        out.push_back(text.substr(0, cut));
        text.erase(0, cut + (text[cut] == ' '));
    }
    if (!text.empty()) out.push_back(text);
    return out;
}

// ---- Drawing -------------------------------------------------------------------------------------
// All sizes are in points: 1080 points are the height of the window. So an ultrawide window needs no special case.

static void (*vhRect)(float, float, float, float, uint32_t);
static void (*vhText)(const char*, float, float, float, uint32_t, int);
static void (*vhImage)(int, float, float, float, float, float);
static float g_w = 1920, g_h = 1080;  // the window in pixels
static float g_alpha = 1;
static float wide() { return g_w * 1080 / g_h; }
static uint32_t fade(uint32_t c) { return (c & 0xFFFFFF00) | static_cast<uint32_t>(static_cast<float>(c & 0xFF) * g_alpha + 0.5f); }
// On whole pixels, so that thin lines stay sharp.
static void rect(float x, float y, float w, float h, uint32_t c) {
    const float k = g_h / 1080, x0 = std::round(x * k), y0 = std::round(y * k);
    const float x1 = std::max(x0 + 1, std::round((x + w) * k)), y1 = std::max(y0 + 1, std::round((y + h) * k));
    if (w > 0 && h > 0) vhRect(x0 / g_w, y0 / g_h, (x1 - x0) / g_w, (y1 - y0) / g_h, fade(c));
}
enum Align { LEFT, CENTER, RIGHT };
static bool g_simpleFont;  // VISE draws with a font that has no real minus sign and no arrows
static std::string simple(std::string s) {
    for (const auto& [from, to] : {std::pair{"\xE2\x88\x92", '-'}, {"\xE2\x80\xB9", '<'}, {"\xE2\x80\xBA", '>'}})
        for (size_t at; (at = s.find(from)) != std::string::npos;) s.replace(at, 3, 1, to);
    return s;
}
static void text(std::string s, float x, float y, float size, uint32_t c, Align align = LEFT) {
    if (size * g_h / 1080 < 6) return;  // ViceHook draws no smaller letters (the small screen in the menu)
    if (g_simpleFont) s = simple(s);
    vhText(s.c_str(), x / wide(), y / 1080, size / 1080, fade(c), align);
}

constexpr uint32_t kWhite = 0xFFFFFFFF, kDim = 0xC8C8D2FF, kPink = 0xFF3C96FF, kPanel = 0x14101EFF, kUp = 0x6FE8A4FF, kDown = 0xFF7272FF,
                   kGain = 0x1FD65FFF, kLoss = 0xF0202EFF;  // the flash, stronger than the numbers
static uint32_t blend(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        const float p = static_cast<float>((a >> sh) & 255), q = static_cast<float>((b >> sh) & 255);
        out |= static_cast<uint32_t>(p + (q - p) * t + 0.5f) << sh;
    }
    return out;
}
static uint32_t alpha(uint32_t c, float a) { return (c & 0xFFFFFF00) | static_cast<uint32_t>(255 * a + 0.5f); }

constexpr float kMeterW = 384, kMeterH = 100, kMeterGap = 10, kPad = 16;

// The marker: a picture for each level, our own or the one of the game (tools/get_icons.py). Without pictures: a white line.
// The faces of the profile come first (four levels, two warnings, Irredeemable), then the hearts of the relationship.
constexpr int ICONS = 11;
static const char* const kIconFile[ICONS] = {"profile-0", "profile-1", "profile-2", "profile-3", "profile-warning-1", "profile-warning-2",
                                             "profile-warning-3", "relationship-0", "relationship-1", "relationship-2", "relationship-3"};
static int g_icon[ICONS] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static int iconOf(int which, int level, int warning) {
    return which == REL ? 7 + level : warning >= 1 && warning <= 3 ? 3 + warning : level;
}

// The bar: one block for each level, filled up to the score. The change is a lighter piece next to the marker.
// The notches: one for each point, a longer one for each fifth point, and a full one for each tenth.
constexpr float kTick = 3, kBarH = 12, kIcon = 34, kOver = 11;  // kOver: how far the icon can go over the ends of the bar
namespace tabs {
static void round(float x, float y, float w, float h, float r, uint32_t c);
static void drawMeter(const State& st, int which, float x, float y, float k, Ms now);
}
// ROUND: the blocks have round corners (the meter as a card, in menu.inc).
static void drawBar(const Scale& s, float v, const Meter* m, bool change, uint32_t color, int icon, float x, float y, float w, float k, bool round = false, bool ruler = true) {
    const float h = kBarH * k, px = 1080 / g_h;  // px: one pixel in points
    auto at = [&](float score) { return x + fraction(s, score) * w; };
    auto block = [&](float a, float b, uint32_t c) { round ? tabs::round(a, y, b - a, h, 3 * k, c) : rect(a, y, b - a, h, c); };
    for (int i = 0; i < LEVELS; i++) {
        const float a = at(s.start[i]) + (i ? kTick * k / 2 : 0), b = (i + 1 < LEVELS ? at(s.start[i + 1]) - kTick * k / 2 : x + w);
        block(a, b, 0xFFFFFF38);
        block(a, std::min(b, at(v)), color);
        if (m && change) {
            const float lo = std::max(a, at(std::min(m->value - m->delta, v))), hi = std::min(b, at(std::max(m->value - m->delta, v)));
            rect(lo, y, hi - lo, h, m->delta > 0 ? 0xFFFFFFA0 : alpha(kDown, 0.85f));
        }
    }
    const bool every = w / (s.hi - s.lo) >= 2.9f * px;  // with less space, the single points would run together
    for (int p = static_cast<int>(s.lo) + 1; ruler && p < static_cast<int>(s.hi); p++) {
        if ((p % 5 && !every) || 5 * w / (s.hi - s.lo) < 7 * px) continue;  // none at all on the small screen in the menu
        bool edge = false;  // the gap between two levels is a notch itself
        for (float start : s.start) edge |= std::fabs(static_cast<float>(p) - start) < 1.5f;
        if (edge) continue;
        const float part = p % 10 == 0 ? 1 : p % 5 == 0 ? 0.75f : 0.5f;
        rect(at(static_cast<float>(p)), y + h * (1 - part), px, h * part, static_cast<float>(p) < v ? alpha(kPanel, 0.9f) : alpha(kWhite, 0.6f));  // dark on the color, light on the empty part
    }
    if (icon >= 0 && vhImage) {
        const float size = kIcon * k, left = std::min(x + w + kOver * k - size, std::max(x - kOver * k, at(v) - size / 2));
        vhImage(icon, left / wide(), (y + h / 2 - size / 2) / 1080, size / wide(), size / 1080, g_alpha);
        return;
    }
    const float mx = std::min(x + w - 2 * k, std::max(x + 2 * k, at(v)));  // the marker stays on the bar at both ends
    rect(mx - 4 * k, y - 6 * k, 8 * k, h + 12 * k, kPanel);
    rect(mx - 2 * k, y - 5 * k, 4 * k, h + 10 * k, kWhite);
}

// Who, the lock and the warnings: the small text at the top right of a meter.
static std::string tagOf(const State& st, int which) {
    std::string tag = which == REL ? st.now.locked ? "locked by the story" : st.set.lock[REL] ? "locked" : "" : kNames[which];
    if (which != REL && st.set.lock[which] && !frozen(st.now, which)) tag += ", locked";
    if (which != REL && (st.now.warning[which] == 1 || st.now.warning[which] == 2)) tag += ", warning " + std::to_string(st.now.warning[which]) + " of 2";
    return tag;
}
static float glassOf(const Settings& s) { return 1 - 0.1f * static_cast<float>(s.glass); }
static void drawMeter(const State& st, int which, float x, float y, float k, Ms now) {
    if (st.tabbed) return tabs::drawMeter(st, which, x, y, k, now);
    const Scale& s = scaleOf(which);
    const Meter& m = st.meter[which];
    const float v = shownValue(m, now), w = kMeterW * k;
    const bool change = now < m.until && std::fabs(m.delta) >= 0.05f;
    const uint32_t color = s.color[levelOf(s, v)];
    rect(x, y, w, kMeterH * k, alpha(kPanel, glassOf(st.set)));
    rect(x, y, 4 * k, kMeterH * k, color);
    const float left = x + (4 + kPad) * k, right = x + w - kPad * k;
    text(s.title, left, y + 8 * k, 14 * k, kDim);
    text(tagOf(st, which), right, y + 8 * k, 14 * k, kDim, RIGHT);
    text(levelName(st.now, which, v), left, y + 25 * k, 24 * k, kWhite);
    text(number(v, false), right, y + 25 * k, 24 * k, kWhite, RIGHT);
    if (change) text(number(m.delta, true), right - 58 * k, y + 30 * k, 18 * k, m.delta > 0 ? kUp : kDown, RIGHT);
    const uint32_t bar = st.set.flash ? blend(color, m.value > m.from ? kGain : kLoss, flashOf(m, now)) : color;
    drawBar(s, v, &m, change, bar, g_icon[iconOf(which, levelOf(s, v), which == REL ? 0 : st.now.warning[which])], left, y + 71 * k, right - left, k, false, st.set.ruler != 0);
}

struct Place { float x, y; };
// The place of a block of meters. Top: below the FPS text. Bottom left: above the map of the game.
// Bottom right: above the phone messages, and UP lines higher, above the menu of the game for a person.
static Place blockAt(int corner, float w, float h, float up) {
    const float side = 29, x = corner == TOP_LEFT || corner == BOTTOM_LEFT ? side : corner == TOP_CENTER ? (wide() - w) / 2 : wide() - side - w;
    return {x, corner == BOTTOM_LEFT ? 800 - h : corner == BOTTOM_RIGHT ? 955 - up - h : corner == TOP_CENTER ? 40.0f : 112.0f};
}
static void drawMeters(const State& s, Ms now) {
    if (!s.ok) return;
    struct Item { int which; float a; };
    std::vector<Item> items;
    for (int i = 0; i < SCORES; i++) {
        if (i != REL && !s.set.characters && i != (s.open ? s.who : s.now.current)) continue;
        if (const float a = opacity(s.meter[i], i == REL ? s.set.relationship : s.set.profile, now, s.open); a > 0) items.push_back({i, a});
    }
    if (items.empty()) return;
    const float k = kScale[s.set.size], step = (kMeterH + kMeterGap) * k;
    Place at = blockAt(s.set.position, kMeterW * k, step * static_cast<float>(items.size()) - kMeterGap * k, lift(s.room, now));
    for (const Item& i : items) {
        g_alpha = i.a;
        drawMeter(s, i.which, at.x, at.y, k, now);
        at.y += step;
    }
    g_alpha = 1;
}

constexpr float kMenuW = 640, kRowH = 36, kMenuPad = 22;
static const char* const kLabels[ROWS] = {"Character", "Criminal profile", "Jump to level", "Lock", "Relationship", "Jump to level", "Lock",
                                          "Undo: back to the scores at load", "Profile meter", "Relationship meter", "Show profile of", "Position", "Size", "Flash on a change", "Ruler", "Transparency", "Arrows"};
static const char* const kFooter = "Up / Down: select    Left / Right: change    A / Enter: OK    B / Backspace: close";
static std::string rowValue(const State& s, int row) {
    const int which = scoreOfRow(s, row);
    if (which >= 0) {
        if (!s.ok) return "";
        if (which == REL && s.now.locked) return row == R_REL ? "locked by the story" : "";
        if (row == R_PROFILE_LOCK || row == R_REL_LOCK) return kModes[s.set.lock[which]];
        const float v = wanted(s, which);
        return row == R_PROFILE || row == R_REL ? number(v, false) : levelName(s.now, which, v);
    }
    switch (row) {
        case R_WHO: return kNames[s.who];
        case R_M_PROFILE: return kModes[s.set.profile];
        case R_M_REL: return kModes[s.set.relationship];
        case R_M_WHO: return s.set.characters ? "Jason and Lucia" : "current character";
        case R_POSITION: return kCorners[s.set.position];
        case R_SIZE: return kSizes[s.set.size];
        case R_FLASH: return kModes[s.set.flash];
        case R_RULER: return kModes[s.set.ruler];
        case R_GLASS: return kGlass[s.set.glass];
        case R_ARROWS: return kArrows[s.set.arrows];
    }
    return "";
}
static void drawMenu(const State& s) {
    const bool right = s.set.position == TOP_LEFT || s.set.position == BOTTOM_LEFT;  // never over the meters
    const float center = s.set.position == TOP_CENTER ? (wide() - kMeterW * kScale[s.set.size]) / 2 - kMenuW - 8 : 96;
    const float x = right ? wide() - 96 - kMenuW : std::min(96.0f, center), y = 152, inner = x + kMenuPad, end = x + kMenuW - kMenuPad;
    const float height = 70 + 2 * 30 + PLAIN_ROWS * kRowH + 16 + 56 + 34;
    rect(x, y, kMenuW, height, alpha(kPanel, 0.92f));
    rect(x, y, kMenuW, 4, kPink);
    text("HUD METERS", inner, y + 14, 32, kWhite);
    float ly = y + 66;
    auto heading = [&](const char* t) { text(t, inner, ly + 6, 14, kPink), ly += 30; };
    for (int i = 0; i < PLAIN_ROWS; i++) {
        if (i == R_WHO) heading("CHANGE THE SCORES");
        if (i == R_M_PROFILE) ly += 8, heading("METERS ON THE SCREEN");
        const bool selected = i == s.row;
        const int which = scoreOfRow(s, i);
        const bool dead = (which >= 0 || i == R_UNDO) && (!s.ok || (which >= 0 && frozen(s.now, which)));
        if (selected) rect(x, ly, kMenuW, kRowH, 0xFF3C9660);
        const bool level = i == R_PROFILE_LEVEL || i == R_REL_LEVEL, sub = level || i == R_PROFILE_LOCK || i == R_REL_LOCK;
        text(kLabels[i], inner + (sub ? 20 : 0), ly + 3, 22, dead ? alpha(kDim, 0.5f) : kWhite);
        std::string v = rowValue(s, i);
        if (!v.empty()) v[0] = static_cast<char>(toupper(static_cast<unsigned char>(v[0])));
        const bool arrows = selected && i != R_UNDO && !dead;
        uint32_t color = dead ? alpha(kDim, 0.5f) : selected ? kWhite : kDim;
        if (which >= 0 && !dead) {
            const Scale& sc = scaleOf(which);
            if (level) color = sc.color[levelOf(sc, wanted(s, which))];
        }
        if (arrows) {
            text("\xE2\x80\xB9", end - 246, ly + 1, 24, kWhite);
            text("\xE2\x80\xBA", end, ly + 1, 24, kWhite, RIGHT);
        }
        text(v, i == R_UNDO || (which == REL && dead) ? end : end - 123, ly + 4, 20, color, i == R_UNDO || (which == REL && dead) ? RIGHT : CENTER);
        ly += kRowH;
    }
    ly += 12;
    const std::string status = !s.status.empty() ? s.status : !s.ok ? "Load your story first. Then the menu shows the scores."
                               : "A change is for the loaded game. Your next save keeps it.";
    for (const std::string& l : wrapText(status, 66)) text(l, inner, ly, 18, s.status.empty() ? kDim : kWhite), ly += 25;
    text(kFooter, inner, y + height - 32, 15, kDim);
}

#include "menu.inc"

#ifdef HM_SELFTEST
#include "selftest.inc"
#else
#include "plugin.inc"
#endif
