// The menu with tabs. Its look and its sizes come from the menu of Vice City FPV, which took them from LeonidaFPV by
// DeraFPV (GPL-3.0, github.com/0x-denzel/LeonidaFPV). It needs the drawing functions of ViceHook 0.11. Without them, the
// plain menu in HudMeters.cpp stays. Both use the same rows and the same menuKey.

static void (*vhPoly)(const float*, int, uint32_t);
static void (*vhTextFont)(const char*, float, float, float, uint32_t, int, int);
static float (*vhWidth)(const char*, float);           // only in the font of vhText
static float (*vhWidthFont)(const char*, float, int);  // ViceHook 0.15
enum Face { MEDIUM, SEMIBOLD, BOLD, FACES };
static const char* const kFontFile[FACES] = {"SairaCondensed-Medium.ttf", "SairaCondensed-SemiBold.ttf", "SairaCondensed-Bold.ttf"};
static int g_font[FACES] = {-1, -1, -1};  // our own fonts (ViceHook 0.15), or -1: a font of Windows

namespace tabs {

constexpr uint32_t kRose = 0xFF3D8BFF, kPurple = 0xAA5DD4FF, kTeal = 0x4FD1C5FF, kGlass = 0x1C161EFF, kRowGlass = 0x141016FF, kAmber = 0xFFB020FF;
constexpr float kX = 240, kW = 1440, kPanelY = 302, kPanelH = 620, kLeft = kX + 52, kLeftW = 580, kPaneX = kX + 729, kPaneW = 655, kRow = 52, kStep = 58;
static const char* const kTabs[TABS] = {"CRIMINAL", "RELATIONSHIP", "OPTIONS", "ABOUT"};

// The page is 1920 x 1080 points in the middle of the window. A window narrower than 16:9 gets a smaller page.
static float g_k = 1, g_x, g_y;
static float X(float x) { return g_x + x * g_k; }
static float Y(float y) { return g_y + y * g_k; }
static uint32_t white(float a) { return alpha(kWhite, a); }
static void box(float x, float y, float w, float h, uint32_t c) { rect(X(x), Y(y), w * g_k, h * g_k, c); }

enum Side { ALL, ONLY_LEFT, ONLY_RIGHT, ONLY_TOP, NOT_TOP_LEFT };
// The corners of a rounded box, in parts of the window. The straight sides are on whole pixels.
static std::vector<float> outline(float x, float y, float w, float h, float r, Side side, int steps = 7) {
    const float k = g_h / 1080, x0 = std::round(X(x) * k), y0 = std::round(Y(y) * k), x1 = std::max(x0 + 1, std::round(X(x + w) * k)), y1 = std::max(y0 + 1, std::round(Y(y + h) * k));
    r = std::min({r * g_k * k, (x1 - x0) / (side == ONLY_LEFT || side == ONLY_RIGHT ? 1 : 2), (y1 - y0) / 2});
    const bool round[4] = {side != ONLY_RIGHT && side != NOT_TOP_LEFT, side != ONLY_LEFT, side != ONLY_LEFT && side != ONLY_TOP, side != ONLY_RIGHT && side != ONLY_TOP};
    std::vector<float> p;
    for (int corner = 0; corner < 4; corner++) {  // from the top left, with the clock
        const bool left = corner == 0 || corner == 3, top = corner < 2;
        if (!round[corner]) {
            p.push_back((left ? x0 : x1) / g_w), p.push_back((top ? y0 : y1) / g_h);
            continue;
        }
        for (int i = 0; i <= steps; i++) {
            const float a = 3.14159265f * (1 + static_cast<float>(corner) / 2 + static_cast<float>(i) / static_cast<float>(2 * steps));
            p.push_back(((left ? x0 + r : x1 - r) + r * std::cos(a)) / g_w), p.push_back(((top ? y0 + r : y1 - r) + r * std::sin(a)) / g_h);
        }
    }
    return p;
}
static void poly(const std::vector<float>& p, uint32_t c) { vhPoly(p.data(), static_cast<int>(p.size() / 2), fade(c)); }
static void pill(float x, float y, float w, float h, float r, uint32_t c, Side side = ALL) { poly(outline(x, y, w, h, r, side), c); }
// A thin light edge: around the outside, then around the inside. With four round corners, 7 steps are too many points.
static void ring(float x, float y, float w, float h, float r, Side side, int steps) {
    std::vector<float> p = outline(x, y, w, h, r, side, steps), in = outline(x + 1, y + 1, w - 2, h - 2, r - 1, side, steps);
    p.push_back(p[0]), p.push_back(p[1]);
    p.insert(p.end(), in.begin(), in.end()), p.push_back(in[0]), p.push_back(in[1]);
    poly(p, white(0.14f));
}
static void dot(float x, float y, float r, uint32_t c) { pill(x - r, y - r, 2 * r, 2 * r, r, c); }
// The pink and purple: round ends in one color, and thin bars between them.
static void glow(float x, float y, float w, float h, float r) {
    const float k = g_h / 1080, x0 = std::round(X(x + r) * k), x1 = std::round(X(x + w - r) * k), y0 = std::round(Y(y) * k), y1 = std::max(y0 + 1, std::round(Y(y + h) * k));
    pill(x, y, r, h, r, kRose, ONLY_LEFT), pill(x + w - r, y, r, h, r, kPurple, ONLY_RIGHT);
    const float n = std::max(1.0f, std::min(96.0f, std::floor((x1 - x0) / 2)));
    for (float i = 0; i < n; i++) {
        const float a = std::round(x0 + (x1 - x0) * i / n), b = std::round(x0 + (x1 - x0) * (i + 1) / n);
        if (b > a) vhRect(a / g_w, y0 / g_h, (b - a) / g_w, (y1 - y0) / g_h, fade(blend(kRose, kPurple, (i + 0.5f) / n)));
    }
}

static std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    return s;
}
// The font of Windows has no real minus sign, but it has a dash.
constexpr int kOther = 2;  // Bahnschrift Bold Condensed
constexpr float kOtherWidth = 0.67f;  // kOtherWidth: against the font of vhText
static std::string forFont(std::string s, Face f) {
    if (g_font[f] < 0)
        for (size_t at; (at = s.find("\xE2\x88\x92")) != std::string::npos;) s.replace(at, 3, "\xE2\x80\x93");
    return s;
}
static float width(Face f, float size, const std::string& s) {  // in points of the page
    if (s.empty()) return 0;
    size *= g_k / 1080;
    // ViceHook lays the text out to measure it. That took most of 9 ms in each frame, so a width is only asked for once.
    static std::map<std::tuple<int, float, std::string>, float> known;
    static float forW = 0, forH = 0;
    if (forW != g_w || forH != g_h || known.size() > 4000) known.clear(), forW = g_w, forH = g_h;
    const auto key = std::make_tuple(g_font[f] >= 0 ? g_font[f] : vhWidthFont ? -1 : -2, size, s);
    if (const auto it = known.find(key); it != known.end()) return it->second * wide() / g_k;
    const std::string t = forFont(s, f);
    const float w = g_font[f] >= 0 ? vhWidthFont(t.c_str(), size, g_font[f]) : vhWidthFont ? vhWidthFont(t.c_str(), size, kOther)
                  : vhWidth ? vhWidth(t.c_str(), size) * kOtherWidth : 0;
    if (w > 0) known[key] = w;  // 0: ViceHook has no window of the game yet
    return w * wide() / g_k;
}
// MID: the middle of the capitals. MOST: a longer text gets smaller letters. Returns the width.
static float write(Face f, float x, float mid, float size, uint32_t c, const std::string& s, Align align = LEFT, float most = 0) {
    float w = width(f, size, s);
    if (most > 0 && w > most) size *= most / w, w = most;
    if (s.empty()) return 0;
    const bool own = g_font[f] >= 0;
    const float em = size * g_k, top = Y(mid) - em * (own ? 0.787f : 0.64f);
    vhTextFont(forFont(s, f).c_str(), X(x) / wide(), top / 1080, em / 1080, fade(c), align, own ? g_font[f] : kOther);
    return w;
}
static std::vector<std::string> lines(Face f, float size, float most, const std::string& s) {
    std::vector<std::string> out;
    std::string line;
    for (size_t at = 0; at < s.size();) {
        const size_t end = std::min(s.find(' ', at), s.size());
        const std::string word = s.substr(at, end - at);
        if (!line.empty() && width(f, size, line + " " + word) > most) out.push_back(line), line.clear();
        line += (line.empty() ? "" : " ") + word;
        at = end + 1;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}
static void chevron(float x, float mid, float way, uint32_t c) {
    const float d = 3 * way, t = 1.9f;  // one shape: no darker point where two lines meet
    float p[] = {x - d - t, mid - 7, x - d + t, mid - 7, x + d + t, mid, x - d + t, mid + 7, x - d - t, mid + 7, x + d - t, mid};
    for (int i = 0; i < 12; i += 2) p[i] = X(p[i]) / wide(), p[i + 1] = Y(p[i + 1]) / 1080;
    vhPoly(p, 6, fade(c));
}

// ---- The rows ------------------------------------------------------------------------------------

static const char* const kAbout[ROWS] = {
    "Whose criminal profile this page shows and changes.",
    "Left and Right change the score by 1 point. Hold the key to go fast. Your next save keeps a change.",
    "Goes to another level of the criminal profile. Your next save keeps a change.",
    "Holds the score, so that the game does not change it.",
    "Left and Right change the score by 1 point. Hold the key to go fast. Your next save keeps a change.",
    "Goes to another level of the relationship. Your next save keeps a change.",
    "Holds the score, so that the game does not change it. The lock of the story comes first.",
    "Brings back all three scores from the moment you loaded your save.",
    "On, off, or dynamic: only for a few seconds when the score changes.",
    "On, off, or dynamic: only for a few seconds when the score changes.",
    "Whose criminal profile is on the screen.",
    "The place of the meters on the screen.",
    "The size of the meters: small, medium, large or huge.",
    "The bar flashes green when a score goes up, and red when it goes down."};
static const int* toggleOf(const State& s, int row) {
    return row == R_PROFILE_LOCK || row == R_REL_LOCK ? &s.set.lock[scoreOfRow(s, row)] : row == R_FLASH ? &s.set.flash : nullptr;
}
static bool sliderRow(int row) { return row == R_PROFILE || row == R_REL; }
static float knobOf(const State& s, int row) {
    if (const int* on = toggleOf(s, row)) return static_cast<float>(*on);
    const int which = scoreOfRow(s, row);
    return sliderRow(row) ? fraction(scaleOf(which), wanted(s, which)) : 0;
}
static bool deadRow(const State& s, int row) {
    const int which = scoreOfRow(s, row);
    return (which >= 0 || row == R_UNDO) && (!s.ok || (which >= 0 && frozen(s.now, which)));
}
static void drawRow(const State& s, int row, float y, bool on, float knob) {
    const float mid = y + kRow / 2, right = kLeft + kLeftW - 22;
    const bool dead = deadRow(s, row);
    float left = right;  // where the label must end
    if (dead) {
        if (s.ok && sliderRow(row)) left -= write(SEMIBOLD, right, mid, 26, white(0.62f), row == R_REL ? "LOCKED BY THE STORY" : "IRREDEEMABLE", RIGHT);
    } else if (const int* is = toggleOf(s, row)) {
        left = right - 58;
        pill(left, mid - 16, 58, 32, 16, on ? *is ? kWhite : 0x00000038 : *is ? kTeal : white(0.18f));
        dot(left + 16 + knob * 26, mid, 12, on && *is ? kRose : kWhite);
    } else if (sliderRow(row)) {
        const float w = 150;
        left = right - 104 - w;
        pill(left, mid - 3, w, 6, 3, white(on ? 0.35f : 0.18f));
        if (knob > 0.04f && on) pill(left, mid - 3, w * knob, 6, 3, kWhite);
        else if (knob > 0.04f) glow(left, mid - 3, w * knob, 6, 3);
        dot(left + w * knob, mid, 9, kWhite);
        write(SEMIBOLD, right, mid, 26, kWhite, rowValue(s, row), RIGHT, 84);
    } else if (row != R_UNDO) {
        const uint32_t c = white(on ? 1 : 0.62f);
        chevron(right - 4, mid, 1, c), left -= 20;
        left -= write(SEMIBOLD, left, mid, 26, c, upper(rowValue(s, row)), RIGHT, 300);
        chevron(left - 14, mid, -1, c), left -= 20;
    }
    write(SEMIBOLD, kLeft + 22, mid, 28, white(dead ? 0.4f : 1), upper(kLabels[row]), LEFT, left - 18 - (kLeft + 22));
}

// ---- The right side ------------------------------------------------------------------------------

static void heading(const std::string& title, const std::string& sub) {
    write(BOLD, kPaneX, 366, 44, kWhite, upper(title), LEFT, kPaneW);
    write(MEDIUM, kPaneX, 406, 24, white(0.62f), upper(sub), LEFT, kPaneW);
}
static std::string rangeOf(const Scale& s, int level) {
    const float lo = level ? s.start[level] + (s.above ? 1.0f : 0.0f) : s.lo, hi = level + 1 < LEVELS ? s.start[level + 1] - (s.above ? 0.0f : 1.0f) : s.hi;
    return number(lo, false) + " to " + number(hi, false);
}
static void drawScore(const State& st, int which, Ms now) {
    if (!st.ok) return heading("Load your story", "Then this page shows your scores");
    const Scale& s = scaleOf(which);
    const int level = which != REL && frozen(st.now, which) ? -1 : levelOf(s, st.now.v[which]);  // -1: Irredeemable, below all levels
    heading(levelName(st.now, which, st.now.v[which]), which == REL ? "Jason and Lucia" : std::string(kNames[which]) + "'s criminal profile");
    drawMeter(st, which, X(kPaneX), Y(438), 1.6f * g_k, now);
    write(MEDIUM, kPaneX + kPaneW, 470, 25, white(0.62f), "AT LOAD", RIGHT);
    write(BOLD, kPaneX + kPaneW, 508, 40, kWhite, number(st.load.v[which], false), RIGHT, 72);
    float y = 634;
    for (int i = LEVELS - 1; i >= 0; i--, y += kStep) {
        const bool here = i == level;
        if (here) pill(kPaneX, y, kPaneW, kRow, 9, white(0.08f)), box(kPaneX, y, 4, kRow, s.color[i]);
        if (const int icon = g_icon[iconOf(which, i, 0)]; icon >= 0 && vhImage)
            vhImage(icon, X(kPaneX + 16) / wide(), Y(y + 7) / 1080, 38 * g_k / wide(), 38 * g_k / 1080, (here ? 1 : 0.6f) * g_alpha);
        write(SEMIBOLD, kPaneX + 71, y + kRow / 2, 27, here ? s.color[i] : white(0.62f), upper(s.name[i]));
        write(MEDIUM, kPaneX + kPaneW - 18, y + kRow / 2, 25, white(here ? 1 : 0.62f), rangeOf(s, i), RIGHT);
    }
}
// A small drawn screen with the meters at their place. The mod cannot copy the picture of the game.
static void drawScreen(const State& st, Ms now) {
    heading("Your screen", "The meters at their place and size");
    const float h = std::min(368.0f, kPaneW * 1080 / wide()), w = h * wide() / 1080, x = kPaneX + (kPaneW - w) / 2, y = 440 + (368 - h) / 2, k = h / 1080, ground = y + h * 0.58f;
    for (float i = 0; i < 24; i++) box(x, y + (ground - y) * i / 24, w, (ground - y) / 24, blend(0x3A2346FF, 0x8A3F63FF, i / 23));
    box(x, ground, w, y + h - ground, 0x1A151FFF);
    float left = x;
    for (const float tall : {60.0f, 95.0f, 48.0f, 120.0f, 76.0f, 140.0f, 64.0f, 104.0f, 52.0f, 88.0f, 130.0f, 70.0f, 98.0f}) {  // a city
        const float t = tall * 0.8f * h / 368;
        box(left, ground - t, w / 13 - 5, t, 0x18111EC0), left += w / 13;
    }
    box(x + w * 0.016f, y + h * 0.765f, h * 0.222f, h * 0.2f, white(0.10f));  // the map of the game
    std::vector<int> shown;
    for (int i = 0; i < SCORES; i++)
        if ((i == REL ? st.set.relationship : st.set.profile) != OFF && (i == REL || st.set.characters || i == st.now.current)) shown.push_back(i);
    if (st.ok && !shown.empty()) {
        const float z = kScale[st.set.size], step = (kMeterH + kMeterGap) * z;
        Place at = blockAt(st.set.position, kMeterW * z, step * static_cast<float>(shown.size()) - kMeterGap * z, 0);
        for (const int i : shown) drawMeter(st, i, X(x + at.x * k), Y(y + at.y * k), z * k * g_k, now), at.y += step;
    }
    write(MEDIUM, kPaneX, 846, 25, white(0.8f), shown.empty() ? "Both meters are off." : !st.ok ? "Load your story to see the meters here." : "Dynamic: only for a few seconds when the score changes.", LEFT, kPaneW);
}
static void drawAbout(const State& s) {
    write(BOLD, kLeft, 364, 38, kWhite, "CREDITS");
    float y = 420;
    for (const char* line : {"ViceHook by Ethan Aldrich runs the mod.", "karma-control by fartcannon420 found the profile levels.", "vi-natives has the names of the game functions.",
                             "The look of this menu: LeonidaFPV by DeraFPV, and Vice City FPV.", "Fonts: Saira Condensed by Omnibus-Type.", "Free software, GPL-3.0."})
        write(MEDIUM, kLeft, y, 25, white(0.8f), line, LEFT, kLeftW), y += 33;
    heading("HUD Meters", std::string("Version ") + kVersion);
    const std::string key = keyName(s.set.key), pad = padName(s.set.pad);
    const std::pair<const char*, std::string> facts[] = {{"OPEN OR CLOSE THE MENU", key.empty() ? pad : pad.empty() ? key : key + ", or " + pad}, {"A DYNAMIC METER STAYS", std::to_string(s.set.seconds) + " seconds"},
                                                         {"SAVE BACKUP", s.set.backup ? "on" : "off"}, {"BACKUPS ARE IN", "HudMeters\\backups"}};
    write(SEMIBOLD, kPaneX, 440, 24, kRose, "By: Wozman (bwcon)");
    y = 468;
    for (const auto& f : facts) {
        write(MEDIUM, kPaneX, y + 25, 25, white(0.62f), f.first);
        write(SEMIBOLD, kPaneX + kPaneW, y + 25, 28, kWhite, upper(f.second), RIGHT, kPaneW - 280);
        box(kPaneX, y + 49, kPaneW, 1, white(0.14f));
        y += 50;
    }
    write(MEDIUM, kPaneX, 702, 25, white(0.8f), "To change the key, the seconds or the backup, open the file", LEFT, kPaneW);
    write(MEDIUM, kPaneX, 735, 25, white(0.8f), "HudMeters\\HudMeters.ini and start the game again.", LEFT, kPaneW);
}

// ---- The page ------------------------------------------------------------------------------------

static void glide(float& v, float to, float seconds) {  // about 130 ms to the target
    v += (to - v) * (1 - std::exp(-seconds * 22));
    if (std::fabs(to - v) < 0.004f) v = to;
}
static void drawFrame(const State& s, Motion& m, float dt) {
    const std::string version = std::string("VERSION ") + kVersion;
    const float px = kX + write(BOLD, kX, 162, 74, kWhite, "HUD METERS") + 22;
    const char* const kind = "RELATIONSHIP + CRIMINAL PROFILE";
    const float wide20 = width(SEMIBOLD, 20, kind) + 22;
    glow(px, 136, wide20, 28, 6);
    write(SEMIBOLD, px + wide20 / 2, 150, 20, kWhite, kind, CENTER);
    write(SEMIBOLD, px, 178, 20, white(0.85f), version);

    float x[TABS + 1] = {kX + 12};
    for (int i = 0; i < TABS; i++) x[i + 1] = x[i] + width(BOLD, 34, kTabs[i]) + 56;
    pill(kX, 226, x[TABS] + 12 - kX, 76, 14, alpha(kGlass, 0.62f), ONLY_TOP);
    const float w = x[s.tab + 1] - x[s.tab];
    if (m.tabW <= 0) m.tabX = x[s.tab], m.tabW = w;
    glide(m.tabX, x[s.tab], dt), glide(m.tabW, w, dt);
    for (float i = 0; i < 35; i++) box(m.tabX, 226 + 2 * i, m.tabW, 2, alpha(kRose, 0.03f + 0.39f * i / 34));
    for (float i = 0; i < 48; i++) box(m.tabX + m.tabW * i / 48, 296, m.tabW / 48, 6, blend(kRose, kPurple, 1 - std::fabs((i + 0.5f) / 24 - 1)));
    for (int i = 0; i < TABS; i++) write(i == s.tab ? BOLD : SEMIBOLD, (x[i] + x[i + 1]) / 2, 263, 34, white(i == s.tab ? 1 : 0.88f), kTabs[i], CENTER);

    pill(kX, kPanelY, kW, kPanelH, 16, alpha(kGlass, 0.84f), NOT_TOP_LEFT);
    ring(kX, kPanelY, kW, kPanelH, 16, NOT_TOP_LEFT, 7);
    box(kX + 680, kPanelY + 44, 1, kPanelH - 88, white(0.14f));

    write(SEMIBOLD, kX + 6, 960, 22, white(0.72f), "HUD METERS // " + version);
    const bool rows = s.tab != TAB_ABOUT;
    const struct { const char *key, *what; bool on; } hints[] = {{s.pad ? "B" : "ESC", "CLOSE", true}, {"BACKSPACE", "BACK", !s.pad}, {s.pad ? "LB RB" : "Q  E", "TABS", true}, {"<  >", "CHANGE", rows}, {s.pad ? "A" : "ENTER", "SELECT", rows}};
    float right = kX + kW - 12;
    for (const auto& h : hints) {
        if (!h.on) continue;
        right -= write(SEMIBOLD, right, 960, 26, kWhite, h.what, RIGHT) + 14;
        const float key = width(SEMIBOLD, 20, h.key) + 24;
        pill(right - key, 940, key, 40, 5, white(0.24f));
        write(SEMIBOLD, right - key / 2, 960, 20, kWhite, h.key, CENTER);
        right -= key + 36;
    }
}
// Each frame, also for a moment after the menu closed.
static void draw(const State& s, Motion& m, Ms now) {
    if (!s.open && m.open <= 0) return void(m = Motion{});
    const float dt = m.at ? std::min(0.1f, static_cast<float>(now - m.at) / 1000) : 0;
    m.at = now;
    glide(m.open, s.open ? 1.0f : 0.0f, dt);
    g_k = std::min(1.0f, wide() / 1536), g_x = (wide() - 1920 * g_k) / 2, g_y = (1080 - 1080 * g_k) / 2 + (1 - m.open) * 18;
    g_alpha = m.open;
    rect(0, 0, wide(), 1080, 0x0E0A108C);
    const RowList list = rowsOf(s.tab);
    const int n = list.n + list.undo;
    auto rowAt = [&](int i) { return i < list.n ? list.first + i : static_cast<int>(R_UNDO); };
    auto top = [](float i) { return kPanelY + 44 + i * kStep; };
    if (m.tab != s.tab) {  // another page: nothing slides there from the old one
        m.page = m.tab < 0 ? 1.0f : 0.0f, m.sel = -1, m.tab = s.tab;
        for (int i = 0; i < n; i++) m.knob[i] = knobOf(s, rowAt(i));
    }
    glide(m.page, 1, dt);
    drawFrame(s, m, dt);
    g_alpha = m.open * m.page;
    for (int i = 0; i < n; i++) {
        pill(kLeft, top(static_cast<float>(i)), kLeftW, kRow, 9, alpha(kRowGlass, 0.72f));
        if (rowAt(i) != s.row) continue;
        if (m.sel < 0) m.sel = static_cast<float>(i);
        glide(m.sel, static_cast<float>(i), dt);
    }
    if (n && m.sel >= 0) glow(kLeft, top(m.sel), kLeftW, kRow, 9);
    for (int i = 0; i < n; i++) {
        glide(m.knob[i], knobOf(s, rowAt(i)), dt);
        drawRow(s, rowAt(i), top(static_cast<float>(i)), rowAt(i) == s.row, m.knob[i]);
    }
    if (n) {
        const bool warn = !s.status.empty() && s.status.rfind("Changed", 0);
        const std::string about = !s.status.empty() ? s.status : !s.ok && s.tab != TAB_METERS ? "Load your story first. Then the menu shows the scores." : kAbout[s.row];
        const std::vector<std::string> l = lines(MEDIUM, 24, kLeftW, about);
        float mid = l.size() > 2 ? 820.0f : 850.0f;
        for (const std::string& t : l) write(MEDIUM, kLeft, mid, 24, warn ? kAmber : white(0.7f), t), mid += 30;
    }
    if (s.tab == TAB_PROFILE) drawScore(s, s.who, now);
    else if (s.tab == TAB_REL) drawScore(s, REL, now);
    else if (s.tab == TAB_METERS) drawScreen(s, now);
    else drawAbout(s);
    g_alpha = 1;
}

// ---- Messages ------------------------------------------------------------------------------------
// A message is a small card at the top right, in the look of the menu. Several mods have such cards, so they share a list
// of places in the memory of the game: each card stands below the older ones, from whichever mod (MENU_RULES, "Cards").

struct CardPlace {          // all zero: free
    volatile LONG64 until;  // GetTickCount64 when the card goes away. A place in the past is free.
    volatile LONG64 since;  // when it came: the older card is higher
    float height;           // with the gap below it, in lines of a 1080 screen
    float spare;
};
constexpr int kPlaces = 16;
static CardPlace g_noPlaces[kPlaces];
static CardPlace* g_places = g_noPlaces;  // the plugin puts the shared list here

struct Card {
    std::string text;
    bool warn;
    Ms since = 0, until = 0;  // 0: not on the screen yet
    int place = -1;
    float y = -1;
};
static std::vector<Card> g_cards;
static Ms g_cardsAt;
static void say(const std::string& text, bool warn) {
    if (g_cards.size() < 8) g_cards.push_back({text, warn});
}
constexpr float kCardW = 520, kCardLine = 32, kCardTop = 40;
static void drawCards(Ms now) {
    const float dt = g_cardsAt ? std::min(0.1f, static_cast<float>(now - g_cardsAt) / 1000) : 0;
    g_cardsAt = now;
    g_cards.erase(std::remove_if(g_cards.begin(), g_cards.end(), [&](const Card& c) { return c.until && now >= c.until; }), g_cards.end());
    if (g_cards.empty()) return;
    g_k = std::min(1.0f, wide() / 1536), g_x = wide() - 1920 * g_k, g_y = 0;
    if (width(SEMIBOLD, 26, "HUD") <= 0) return;  // ViceHook has no window of the game yet: the time of the card does not run
    for (Card& c : g_cards) {
        const std::vector<std::string> l = lines(SEMIBOLD, 26, kCardW - 64, c.text);
        const float h = 28 + kCardLine * static_cast<float>(l.size());
        if (!c.until) {
            const Ms more = c.text.size() > 40 ? (c.text.size() - 40) * 50 : 0;  // a longer text stays longer
            c.since = now, c.until = now + std::min<Ms>(10000, 4000 + more);
            for (int i = 0; i < kPlaces && c.place < 0; i++) {
                const LONG64 old = g_places[i].until;
                if (old > static_cast<LONG64>(now) || InterlockedCompareExchange64(&g_places[i].until, static_cast<LONG64>(c.until), old) != old) continue;
                g_places[i].since = static_cast<LONG64>(now), g_places[i].height = (h + 12) * g_k, c.place = i;
            }
        }
        float y = kCardTop * g_k;
        for (int i = 0; i < kPlaces; i++) {
            const LONG64 since = g_places[i].since, mine = static_cast<LONG64>(c.since);
            if (i != c.place && g_places[i].until > static_cast<LONG64>(now) && (since < mine || (since == mine && i < c.place))) y += g_places[i].height;
        }
        y /= g_k;
        if (c.y < 0) c.y = y;
        glide(c.y, y, dt);
        const float in = std::min(1.0f, static_cast<float>(now - c.since) / 250), ease = (1 - in) * (1 - in) * (1 - in), x = 1920 - 40 - kCardW + ease * 36;
        g_alpha = std::min(in, static_cast<float>(c.until - now) / 300);
        pill(x, c.y, kCardW, h, 12, alpha(kGlass, 0.9f));
        ring(x, c.y, kCardW, h, 12, ALL, 6);
        if (c.warn) pill(x + 14, c.y + 12, 6, h - 24, 3, kAmber);
        else
            for (float i = 0; i < 16; i++) box(x + 14, c.y + 12 + (h - 24) * i / 16, 6, (h - 24) / 16, blend(kRose, kPurple, i / 15));
        for (size_t i = 0; i < l.size(); i++) write(SEMIBOLD, x + 36, c.y + 14 + kCardLine * (static_cast<float>(i) + 0.5f), 26, kWhite, l[i]);
    }
    g_alpha = 1;
}

}  // namespace tabs
