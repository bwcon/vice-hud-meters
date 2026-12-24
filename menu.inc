// The menu with tabs, in the look "Slipstream" that all mods of this author share: leaning cards and two leaning windows.
// Each mod has its own colors. It needs the drawing functions of ViceHook 0.11. Without them, the plain menu in
// HudMeters.cpp stays. Both use the same rows and the same menuKey.

static void (*vhPoly)(const float*, int, uint32_t);
static void (*vhTextFont)(const char*, float, float, float, uint32_t, int, int);
static float (*vhWidth)(const char*, float);           // only in the font of vhText
static float (*vhWidthFont)(const char*, float, int);  // ViceHook 0.15
enum Face { HEAD, BOLD, SLIM, PLAIN,  // the title and the headings; tabs and rows; values; long texts
            PSYCHO, RAGE, HARD, PRO, LOST, EMPTY, CRIME, LOVE, HOT, FACES };  // the names of the levels on the meters
constexpr int MENU_FACES = PSYCHO;
static const char* const kFontFile[FACES] = {"GoldmanSlanted-Bold.ttf", "ChakraPetch-BoldItalic.ttf", "ChakraPetch-MediumItalic.ttf", "ChakraPetch-Medium.ttf",
    "RubikGlitch-Regular.ttf", "ProtestRevolution-Regular.ttf", "BlackOpsOne-Regular.ttf", "Cinzel-Bold.ttf", "MetalMania-Regular.ttf",
    "RubikDistressed-Regular.ttf", "SpecialElite-Regular.ttf", "Pacifico-Regular.ttf", "MrDafoe-Regular.ttf"};
static int g_font[FACES] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};  // our own fonts (ViceHook 0.15), or -1: a font of Windows

namespace tabs {

// The colors of this mod.
constexpr uint32_t kG[3] = {0xFF3D8BFF, 0xD44CB0FF, 0xAA5DD4FF}, kPan[2] = {0x3A1B49FF, 0x1C0E29FF}, kAcc = 0xFFA6D0FF, kInk = 0x1C0E29FF, kAmber = 0xFFB020FF;
// The left window has the rows, the right one the details.
constexpr float kLean = 0.14f, kTabX = 150, kTabW = 210, kTabStep = 68, kTop = 232, kHigh = 640, kLeft = 372, kLeftW = 590, kRight = 974, kRightW = 690;
constexpr float kRowX = kLeft + 26, kRowW = kLeftW - 52, kRow = 58, kStep = 64, kRowEnd = kRowX + kRowW - 16, kIn = kRight + 40, kOut = kRight + kRightW - 40;
static const char* const kTabs[TABS] = {"Criminal", "Relationship", "Options", "About"};

// The page is 1920 x 1080 points in the middle of the window. Its parts go from 226 to 1766, so a narrow window gets a
// smaller page. Everything leans: higher on the page is further to the right. At y 960 there is no shift.
static float g_k = 1, g_x, g_y;
static float X(float x) { return g_x + x * g_k; }
static float Y(float y) { return g_y + y * g_k; }
static float lean(float x, float y) { return x + kLean * (960 - y); }
static uint32_t white(float a) { return alpha(kWhite, a); }
static uint32_t theme(float t) { return t < 0.5f ? blend(kG[0], kG[1], t * 2) : blend(kG[1], kG[2], t * 2 - 1); }
static void flat(float x, float y, float w, float h, uint32_t c) { rect(X(x), Y(y), w * g_k, h * g_k, c); }  // a box that does not lean

// A leaning piece between two pixel lines. Its sides stay on the same line for each piece of a box.
static void piece(float x, float w, float y0, float y1, uint32_t c) {
    const float s = g_h / 1080;
    auto at = [&](float px, float line) { return X(lean(px, (line / s - g_y) / g_k)) * s / g_w; };
    const float p[] = {at(x, y0), y0 / g_h, at(x + w, y0), y0 / g_h, at(x + w, y1), y1 / g_h, at(x, y1), y1 / g_h};
    vhPoly(p, 4, fade(c));
}
static float line(float y) { return std::round(Y(y) * g_h / 1080); }  // to whole pixels, so that the pieces have no seam
static void box(float x, float y, float w, float h, uint32_t c) { piece(x, w, line(y), std::max(line(y) + 1, line(y + h)), c); }
// The color of the windows: from top to bottom.
static void window(float x, float y, float w, float h) {
    const float n = std::max(1.0f, std::min(32.0f, std::floor(h / 6)));
    for (float i = 0; i < n; i++)
        if (const float a = line(y + h * i / n), b = line(y + h * (i + 1) / n); b > a) piece(x, w, a, b, blend(alpha(kPan[0], 0.93f), alpha(kPan[1], 0.96f), (i + 0.5f) / n));
}
// The gradient of the mod from left to right. Each piece goes a bit under the next one, because two soft edges side by
// side let the background through.
static void glow(float x, float y, float w, float h) {
    const float n = std::max(1.0f, std::min(48.0f, std::floor(w / 8))), a = line(y), b = std::max(a + 1, line(y + h));
    for (float i = 0; i < n; i++) piece(x + w * i / n, i + 1 < n ? w / n + 1.5f : w / n, a, b, theme((i + 0.5f) / n));
}
static void edge(float x, float y, float w) {  // the bright line on top of a window: too thin to need leaning ends
    for (float i = 0; i < 48; i++) flat(lean(x, y) + w * i / 48, y, w / 48, 5, theme((i + 0.5f) / 48));
}
static void rule(float x, float y, float w) { flat(lean(x, y), y, w, 1.5f, white(0.16f)); }
static void triangle(float x, float y, float way, uint32_t c) {
    const float a = lean(x, y), p[] = {X(a) / wide(), Y(y - 8) / 1080, X(a + way * 10) / wide(), Y(y) / 1080, X(a) / wide(), Y(y + 8) / 1080};
    vhPoly(p, 3, fade(c));
}

static std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    return s;
}
static std::string capital(std::string s) {
    if (!s.empty()) s[0] = upper(s.substr(0, 1))[0];
    return s;
}
// The font of Windows has no real minus sign, but it has a dash.
constexpr int kOther = 2;  // Bahnschrift Bold Condensed
constexpr float kOtherWidth = 0.70f;  // about, against the font of vhText
constexpr float kAscent[FACES] = {0.9f, 0.992f, 0.992f, 0.992f, 0.935f, 0.960f, 0.914f, 0.976f, 0.942f, 0.935f, 0.703f, 1.303f, 0.981f}, kOtherAscent = 1;  // from the top of a text to its baseline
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
// Y is the baseline. MOST: a longer text gets smaller letters, down to 75 %, and then it ends with "...". Returns the width.
static float put(Face f, float x, float y, float size, uint32_t c, std::string s, Align align = LEFT, float most = 0) {
    float w = width(f, size, s);
    if (most > 0 && w > most) {
        size *= std::max(0.75f, most / w), w = width(f, size, s);
        if (w > most * 1.03f) {
            do {
                while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();  // all bytes of the last letter
                if (!s.empty()) s.pop_back();
            } while (!s.empty() && width(f, size, s + "...") > most);
            s += "...", w = width(f, size, s);
        }
    }
    if (s.empty()) return 0;
    const bool own = g_font[f] >= 0;
    vhTextFont(forFont(s, f).c_str(), X(x) / wide(), (Y(y) - size * g_k * (own ? kAscent[f] : kOtherAscent)) / 1080, size * g_k / 1080, fade(c), align, own ? g_font[f] : kOther);
    return w;
}
static float write(Face f, float x, float y, float size, uint32_t c, const std::string& s, Align align = LEFT, float most = 0) { return put(f, lean(x, y), y, size, c, s, align, most); }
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
    "The bar and the light behind the arrows flash green when a score goes up, and red when it goes down.",
    "The notches on the bars, one for each point. Every 5 and every 10 points, there is a longer one.",
    "How much of the game you see through the meters. The text and the bar stay solid.",
    "The arrows next to a change: white, or green for up and red for down."};
static const int* toggleOf(const State& s, int row) {
    return row == R_PROFILE_LOCK || row == R_REL_LOCK ? &s.set.lock[scoreOfRow(s, row)] : row == R_FLASH ? &s.set.flash : row == R_RULER ? &s.set.ruler : nullptr;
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
    const float base = y + kRow / 2 + 27 * 0.36f, mid = y + kRow / 2;
    const bool dead = deadRow(s, row);
    const uint32_t c = on ? kWhite : kAcc;
    float used = 0;  // by the value
    if (dead) {
        if (s.ok && sliderRow(row)) used = write(SLIM, kRowEnd + 8, base, 26, white(on ? 0.9f : 0.62f), row == R_REL ? "Locked by the story" : "Irredeemable", RIGHT, 270);
    } else if (const int* is = toggleOf(s, row)) {
        used = 120;
        for (int i = 0; i < 2; i++) {
            const bool here = i == *is;
            const float x = kRowEnd - 112 + static_cast<float>(i) * 62;
            box(x, y + 10, 59, kRow - 20, !here ? 0x00000066 : i ? c : white(0.4f));
            write(BOLD, x + 29.5f, mid + 7, 19, !here ? white(0.6f) : i ? kInk : kWhite, i ? "ON" : "OFF", CENTER);
        }
    } else if (sliderRow(row)) {
        used = 240;
        for (float i = 0; i < 12; i++) box(kRowEnd - 238 + i * 13.5f, y + 13, 9, kRow - 26, i < std::round(knob * 12) ? c : white(0.22f));
        write(BOLD, kRowEnd + 8, base, 27, kWhite, rowValue(s, row), RIGHT, 74);
    } else if (row != R_UNDO) {
        used = write(SLIM, kRowEnd - 11, base, 26, c, capital(rowValue(s, row)), RIGHT, 270);
        triangle(kRowEnd, mid, 1, c), triangle(kRowEnd - 24 - used, mid, -1, c);
    }
    write(BOLD, kRowX + 12, base, 27, white(dead ? on ? 0.7f : 0.45f : 1), kLabels[row], LEFT, kRowW - 60 - used);
}

// ---- The meters ----------------------------------------------------------------------------------
// A card of dark glass with round corners and a strip in the color of the level. Everything here is in points of the card.

static float snap(float v) { return std::round(v * g_h / 1080); }  // points of the window to whole pixels
// The corners of a round box in pixels, clockwise. Returns the number of points.
static int corners(float* p, float x0, float y0, float x1, float y1, float r) {
    constexpr int each = 7;
    const float cx[4] = {x1 - r, x1 - r, x0 + r, x0 + r}, cy[4] = {y0 + r, y1 - r, y1 - r, y0 + r};
    for (int i = 0; i < 4 * each; i++) {
        const float a = 1.57079633f * (static_cast<float>(i / each) - 1 + static_cast<float>(i % each) / (each - 1));
        p[2 * i] = (cx[i / each] + r * std::cos(a)) / g_w, p[2 * i + 1] = (cy[i / each] + r * std::sin(a)) / g_h;
    }
    return 4 * each;
}
// In points of the window, for drawBar.
static void round(float x, float y, float w, float h, float r, uint32_t c) {
    const float x0 = snap(x), y0 = snap(y), x1 = snap(x + w), y1 = snap(y + h);
    if (x1 <= x0 || y1 <= y0) return;
    float p[56];
    vhPoly(p, corners(p, x0, y0, x1, y1, std::min({r * g_h / 1080, (x1 - x0) / 2, (y1 - y0) / 2})), fade(c));
}
// A round box with colors from top to bottom. Its pieces meet on whole pixels, so the glass has no seams.
static void shade(float x, float y, float w, float h, float r, uint32_t top, uint32_t low) {
    const float x0 = snap(X(x)), y0 = snap(Y(y)), x1 = snap(X(x + w)), y1 = snap(Y(y + h)), high = y1 - y0;
    r = std::min({r * g_k * g_h / 1080, (x1 - x0) / 2, high / 2});
    auto in = [&](float at) {  // how far the side is in at this height
        const float d = r - std::min(at, high - at);
        return d > 0 ? r - std::sqrt(std::max(0.0f, r * r - d * d)) : 0;
    };
    for (float a = 0, b; a < high; a = b) {
        // Thin pieces at the ends, where the corners turn fast. No piece goes over the end of a corner.
        const float bend = std::ceil(r), low_ = high - bend;
        b = a < bend ? std::min(bend, a + std::max(1.0f, std::floor(a / 3))) : a < low_ ? std::min(low_, a + std::ceil(high / 12)) : a + std::max(1.0f, std::floor((high - a) / 4));
        b = std::min(b, high);
        const float p[] = {(x0 + in(a)) / g_w, (y0 + a) / g_h, (x1 - in(a)) / g_w, (y0 + a) / g_h, (x1 - in(b)) / g_w, (y0 + b) / g_h, (x0 + in(b)) / g_w, (y0 + b) / g_h};
        vhPoly(p, 4, fade(blend(top, low, (a + b) / 2 / high)));
    }
}
static void border(float w, float h, float r, uint32_t c) {  // one shape: the outer line, then the inner one (even-odd)
    const float x0 = snap(X(0)), y0 = snap(Y(0)), x1 = snap(X(w)), y1 = snap(Y(h)), t = std::max(1.0f, std::round(1.2f * g_k * g_h / 1080));
    r *= g_k * g_h / 1080;
    float p[116];
    int n = corners(p, x0, y0, x1, y1, r);
    p[2 * n] = p[0], p[2 * n + 1] = p[1], n++;
    const int inner = n;
    n += corners(p + 2 * n, x0 + t, y0 + t, x1 - t, y1 - t, std::max(0.0f, r - t));
    p[2 * n] = p[2 * inner], p[2 * n + 1] = p[2 * inner + 1], n++;
    vhPoly(p, n, fade(c));
}
// Two chevrons, up or down, with a light behind them during a flash. RIGHT: their right side.
constexpr float kArrowW = 13;
static void drawArrows(float right, float mid, bool up, bool colored, float flash) {
    const float x = right - kArrowW, way = up ? 1.0f : -1.0f;
    auto chevron = [&](float y, uint32_t c) {
        const float a = y + 3.3f * way, b = y - 3.3f * way, t = 1.9f, m = x + kArrowW / 2;
        const float at[][2] = {{x, a - t}, {m, b - t}, {right, a - t}, {right, a + t}, {m, b + t}, {x, a + t}};
        float p[12];
        for (int i = 0; i < 6; i++) p[2 * i] = X(at[i][0]) / wide(), p[2 * i + 1] = Y(at[i][1]) / 1080;
        vhPoly(p, 6, fade(c));
    };
    for (float i = 8; i >= 1 && flash > 0.01f; i--) {
        const float more = i * 0.9f - 1.5f, w = kArrowW + 2 * more, h = 17 + 2 * more;
        round(X(right + more - w), Y(mid - h / 2), w * g_k, h * g_k, (5 + more) * g_k, alpha(up ? kGain : kLoss, (colored ? 0.07f : 0.13f) * flash));
    }
    for (const float y : {mid - 3.6f, mid + 3.6f}) chevron(y, !colored ? kWhite : up ? kUp : kDown);
}
// Each level has its own font. The sizes make the names look equally large. BOLD: no font of its own.
struct LevelFont { Face face; float size; };
static LevelFont levelFont(const Scores& now, int which, int level) {
    static constexpr LevelFont kProfileFont[LEVELS] = {{PSYCHO, 23}, {RAGE, 25}, {HARD, 25}, {PRO, 24}}, kRelFont[LEVELS] = {{EMPTY, 22}, {CRIME, 24}, {LOVE, 22}, {HOT, 29}};
    const LevelFont f = which == REL ? kRelFont[level] : now.warning[which] >= 3 ? LevelFont{LOST, 29} : kProfileFont[level];
    return g_font[f.face] >= 0 ? f : LevelFont{BOLD, 24};
}
static void drawMeter(const State& st, int which, float x, float y, float k, Ms now) {
    const Scale& s = scaleOf(which);
    const Meter& m = st.meter[which];
    const float v = shownValue(m, now), glass = glassOf(st.set), flash = st.set.flash ? flashOf(m, now) : 0;
    const bool change = now < m.until && std::fabs(m.delta) >= 0.05f;
    const uint32_t color = s.color[levelOf(s, v)];
    const float page[3] = {g_k, g_x, g_y};
    g_k = k, g_x = x, g_y = y;
    auto say = [&](Face f, float at, float base, float size, uint32_t c, const std::string& t, Align align = LEFT, float most = 0) {
        return size * k * g_h / 1080 < 6 ? 0 : put(f, at, base, size, c, t, align, most);  // no smaller letters (the small screen in the menu)
    };
    constexpr float left = 34, right = kMeterW - 18;
    const uint32_t top = which == REL ? kPan[0] : 0x3A3A40FF, low = which == REL ? kPan[1] : 0x0C0C0EFF;  // purple, or grey to black
    shade(0, 0, kMeterW, kMeterH, 12, alpha(top, glass), alpha(low, glass));
    border(kMeterW, kMeterH, 12, white(0.16f));
    shade(13, 12, 6, kMeterH - 24, 3, color, blend(color, low, 0.35f));
    const float title = say(SLIM, left, 23, 14, kAcc, s.title);
    say(SLIM, right, 23, 14, kAcc, tagOf(st, which), RIGHT, right - left - title - 12);
    const float value = say(BOLD, right, 48, 25, kWhite, number(v, false), RIGHT);
    float end = right - value - 12;  // of the space for the name
    if (change) {
        end = right - std::max(value + 14, 58.0f);
        end -= say(BOLD, end, 47, 18, m.delta > 0 ? kUp : kDown, number(m.delta, true), RIGHT) + 8;
        drawArrows(end, 41, m.delta > 0, st.set.arrows != 0, flash);
        end -= kArrowW + 8;
    }
    const LevelFont font = levelFont(st.now, which, levelOf(s, v));
    std::string name = levelName(st.now, which, v);
    if (font.face == HOT) name.replace(name.find(' '), 1, "  ");  // the T of this font reaches far to the left
    say(font.face, left, 48, font.size, kWhite, name, LEFT, end - left);
    drawBar(s, v, &m, change, blend(color, m.value > m.from ? kGain : kLoss, flash), g_icon[iconOf(which, levelOf(s, v), which == REL ? 0 : st.now.warning[which])],
            X(left), Y(67), (right - left) * k, k, true, st.set.ruler != 0);
    g_k = page[0], g_x = page[1], g_y = page[2];
}

// ---- The right window ----------------------------------------------------------------------------

constexpr float kShow = 588, kShowY = 356;  // the live meter and the small screen do not lean
static float showX(float w, float h) { return lean(kRight + 36, kShowY + h) + kLean * h / 2 + 2 + (kShow - w) / 2; }
static void heading(const std::string& title, const std::string& sub) {
    write(HEAD, kRight + 36, 294, 36, kWhite, upper(title), LEFT, kRightW - 90);
    write(SLIM, kRight + 36, 328, 24, kAcc, sub, LEFT, kRightW - 90);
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
    const float k = kShow / kMeterW, h = kMeterH * k;
    ::drawMeter(st, which, X(showX(kShow, h)), Y(kShowY), k * g_k, now);
    float y = kShowY + h + 24;
    constexpr float step = 54;
    for (int i = LEVELS - 1; i >= 0; i--, y += step) {
        const bool here = i == level;
        if (here) box(kRight + 24, y, kRightW - 48, step - 4, alpha(s.color[i], 0.24f)), box(kRight + 24, y, 6, step - 4, s.color[i]);
        else if (i - 1 != level) rule(kRight + 36, y + step - 2, kRightW - 72);
        float x = kIn;
        if (const int icon = g_icon[iconOf(which, i, 0)]; icon >= 0 && vhImage)
            vhImage(icon, X(lean(x, y + 25)) / wide(), Y(y + 7) / 1080, 36 * g_k / wide(), 36 * g_k / 1080, (here ? 1 : 0.6f) * g_alpha), x += 52;
        write(BOLD, x, y + 35, 26, here ? blend(s.color[i], kWhite, 0.35f) : white(0.8f), s.name[i]);
        write(SLIM, kOut, y + 35, 26, white(here ? 1 : 0.8f), rangeOf(s, i), RIGHT);
    }
    write(BOLD, kIn, y + 35, 26, kAcc, "Score at load");
    write(BOLD, kOut, y + 35, 26, kAcc, number(st.load.v[which], false), RIGHT);
}
// A small drawn screen with the meters at their place. The mod cannot copy the picture of the game.
// With the rows for the look, it shows one large meter with a change every three seconds.
static void drawScreen(const State& st, Ms now) {
    const bool look = st.row == R_FLASH || st.row == R_RULER || st.row == R_GLASS || st.row == R_ARROWS;
    if (look) heading("The look", "A meter when the score changes");
    else heading("Your screen", "The meters at their place and size");
    const float h = std::min(430.0f, kShow * 1080 / wide()), w = h * wide() / 1080, x = showX(w, h), y = kShowY, k = h / 1080, ground = y + h * 0.58f;
    for (float i = 0; i < 24; i++) flat(x, y + (ground - y) * i / 24, w, (ground - y) / 24, blend(0x3A2346FF, 0x8A3F63FF, i / 23));
    flat(x, ground, w, y + h - ground, 0x1A151FFF);
    float left = x;
    for (const float tall : {60.0f, 95.0f, 48.0f, 120.0f, 76.0f, 140.0f, 64.0f, 104.0f, 52.0f, 88.0f, 130.0f, 70.0f, 98.0f}) {  // a city
        const float t = tall * 0.8f * h / 368;
        flat(left, ground - t, w / 13 - 5, t, 0x18111EC0), left += w / 13;
    }
    if (look) {
        State sample;
        sample.tabbed = true, sample.set = st.set, sample.set.lock[REL] = 0;
        const bool up = now / 3000 % 2 != 0;
        Meter& m = sample.meter[REL];
        m.from = up ? 70.0f : 78.0f, m.value = up ? 78.0f : 70.0f, m.delta = m.value - m.from, m.changedAt = now - now % 3000, m.until = now + 1;
        const float z = (w - 60) / kMeterW;
        ::drawMeter(sample, REL, X(x + 30), Y(y + (h - kMeterH * z) / 2), z * g_k, now);
    } else
        flat(x + w * 0.016f, y + h * 0.765f, h * 0.222f, h * 0.2f, white(0.10f));  // the map of the game
    std::vector<int> shown;
    for (int i = 0; i < SCORES; i++)
        if ((i == REL ? st.set.relationship : st.set.profile) != OFF && (i == REL || st.set.characters || i == st.now.current)) shown.push_back(i);
    if (st.ok && !shown.empty() && !look) {
        const float z = kScale[st.set.size], step = (kMeterH + kMeterGap) * z;
        Place at = blockAt(st.set.position, kMeterW * z, step * static_cast<float>(shown.size()) - kMeterGap * z, 0);
        for (const int i : shown) ::drawMeter(st, i, X(x + at.x * k), Y(y + at.y * k), z * k * g_k, now), at.y += step;
    }
    const uint32_t c = alpha(kAcc, 0.5f);
    flat(x, y, w, 2, c), flat(x, y + h - 2, w, 2, c), flat(x, y + 2, 2, h - 4, c), flat(x + w - 2, y + 2, 2, h - 4, c);
    write(PLAIN, kRight + 36, y + h + 40, 23, white(0.87f), look ? "This is a sample. Your scores do not change." : shown.empty() ? "Both meters are off." : !st.ok ? "Load your story to see the meters here." : "Dynamic: only for a few seconds when the score changes.", LEFT, kRightW - 80);
}
static void drawAbout(const State& s) {
    write(HEAD, kRowX + 12, 284, 31, kWhite, "CREDITS");
    float y = 330;
    for (const char* text : {"ViceHook by Ethan Aldrich runs the mod.", "karma-control by fartcannon420 found the profile levels.", "vi-natives has the names of the game functions.",
                             "Original menu design: DeraFPV, the creator of LeonidaFPV. Thank you!", "Fonts: Goldman (slanted for this menu) by the Goldman Project, Chakra Petch by the Chakra Petch Project.",
                             "Free software, GPL-3.0."}) {
        for (const std::string& l : lines(PLAIN, 23, kRowW - 24, text)) write(PLAIN, kRowX + 12, y, 23, white(0.87f), l), y += 30;
        rule(kRowX, y - 14, kRowW), y += 22;
    }
    heading("HUD Meters", std::string("Version ") + kVersion);
    write(BOLD, kIn, 384, 26, kAcc, "By: Wozman (bwcon)");
    const std::string key = upper(keyName(s.set.key)), pad = upper(padName(s.set.pad));
    const std::pair<const char*, std::string> facts[] = {{"Open or close the menu", key.empty() ? pad : pad.empty() ? key : key + ", or " + pad}, {"A dynamic meter stays", std::to_string(s.set.seconds) + " seconds"},
                                                         {"Save backup", s.set.backup ? "On" : "Off"}, {"Backups are in", "HudMeters\\backups"}};
    y = 406;
    for (const auto& f : facts) {
        const float w = write(BOLD, kIn, y + 36, 26, white(0.8f), f.first);
        write(SLIM, kOut, y + 36, 26, kWhite, f.second, RIGHT, kOut - kIn - w - 20);
        rule(kRight + 36, y + 52, kRightW - 72), y += 56;
    }
    y += 34;
    for (const std::string& l : lines(PLAIN, 23, kRightW - 80, "To change the key, the seconds or the backup, open the file HudMeters\\HudMeters.ini and start the game again."))
        write(PLAIN, kIn, y, 23, white(0.87f), l), y += 30;
}

// ---- The page ------------------------------------------------------------------------------------

static void glide(float& v, float to, float seconds) {  // about 130 ms to the target
    v += (to - v) * (1 - std::exp(-seconds * 22));
    if (std::fabs(to - v) < 0.004f) v = to;
}
static void drawFrame(const State& s, Motion& m, float dt) {
    const float title = width(HEAD, 48, "HUD METERS") + 80;
    box(kTabX + 10, 128, title, 82, alpha(kPan[1], 0.75f));
    glow(kTabX, 118, title, 82);
    put(HEAD, lean(kTabX, 200) + 46, 178, 48, kWhite, "HUD METERS");
    const std::string sub = std::string("RELATIONSHIP + CRIMINAL PROFILE  \xC2\xB7  ") + kVersion;
    write(BOLD, kTabX + title + 28, 194, 21, 0x000000B0, sub), write(BOLD, kTabX + title + 26, 192, 21, kWhite, sub);  // a shadow: it stands on the game

    if (m.tabAt < 0) m.tabAt = static_cast<float>(s.tab);
    glide(m.tabAt, static_cast<float>(s.tab), dt);
    for (int i = 0; i < TABS; i++) window(kTabX, kTop + kTabStep * static_cast<float>(i), kTabW, 56);
    box(kTabX - 16, kTop + kTabStep * m.tabAt, kTabW + 20, 56, kAcc);
    for (int i = 0; i < TABS; i++) {
        const float near_ = std::max(0.0f, 1 - std::fabs(m.tabAt - static_cast<float>(i)));
        write(BOLD, kTabX + 22 - 12 * near_, kTop + kTabStep * static_cast<float>(i) + 38, 27, blend(kWhite, kInk, near_), kTabs[i], LEFT, kTabW - 34);
    }

    window(kLeft, kTop, kLeftW, kHigh), window(kRight, kTop, kRightW, kHigh);
    edge(kLeft, kTop, kLeftW), edge(kRight, kTop, kRightW);

    window(kLeft, 886, kRight + kRightW - kLeft, 48);
    const bool rows = s.tab != TAB_ABOUT;
    const struct { const char *key, *what; bool on; } hints[] = {{s.pad ? "A" : "ENTER", "Select", rows}, {nullptr, "Change", rows}, {s.pad ? "LB  RB" : "Q  E", "Tabs", true}, {s.pad ? "B" : "BACKSPACE  ESC", "Back", true}};
    float x = kLeft + 36;
    for (const auto& h : hints) {
        if (!h.on) continue;
        if (h.key) x += write(BOLD, x, 919, 21, kAcc, h.key) + 14;
        else triangle(x + 10, 911, -1, kAcc), triangle(x + 20, 911, 1, kAcc), x += 44;
        x += write(SLIM, x, 919, 21, kWhite, h.what) + 50;
    }
}
// Each frame, also for a moment after the menu closed.
static void draw(const State& s, Motion& m, Ms now) {
    if (!s.open && m.open <= 0) return void(m = Motion{});
    const float dt = m.at ? std::min(0.1f, static_cast<float>(now - m.at) / 1000) : 0;
    m.at = now;
    glide(m.open, s.open ? 1.0f : 0.0f, dt);
    g_k = std::min(1.0f, wide() / 1620), g_x = (wide() - 1920 * g_k) / 2, g_y = (1080 - 1080 * g_k) / 2 + (1 - m.open) * 18;
    g_alpha = m.open;
    rect(0, 0, wide(), 1080, 0x00000061);
    const RowList list = rowsOf(s.tab);
    const int n = list.n + list.undo;
    auto rowAt = [&](int i) { return i < list.n ? list.first + i : static_cast<int>(R_UNDO); };
    const float step = n > 8 ? 57 : kStep, high = std::min(kRow, step - 6);  // nine rows are closer together
    auto top = [&](float i) { return kTop + 24 + i * step; };
    if (m.tab != s.tab) {  // another page: nothing slides there from the old one
        m.page = m.tab < 0 ? 1.0f : 0.0f, m.sel = -1, m.tab = s.tab;
        for (int i = 0; i < n; i++) m.knob[i] = knobOf(s, rowAt(i));
    }
    glide(m.page, 1, dt);
    drawFrame(s, m, dt);
    g_alpha = m.open * m.page;
    int at = -1;
    for (int i = 0; i < n; i++)
        if (rowAt(i) == s.row) at = i;
    if (at >= 0) {
        if (m.sel < 0) m.sel = static_cast<float>(at);
        glide(m.sel, static_cast<float>(at), dt);
    }
    for (int i = 0; i + 1 < n; i++)
        if (i != at && i + 1 != at) rule(kRowX, top(static_cast<float>(i)) + (kRow + step) / 2, kRowW);
    if (n && m.sel >= 0) glow(kRowX - 14, top(m.sel) + (kRow - high) / 2, kRowW + 28, high);
    for (int i = 0; i < n; i++) {
        glide(m.knob[i], knobOf(s, rowAt(i)), dt);
        drawRow(s, rowAt(i), top(static_cast<float>(i)), i == at, m.knob[i]);
    }
    if (n) {
        const bool warn = !s.status.empty() && s.status.rfind("Changed", 0);
        const std::string about = !s.status.empty() ? s.status : !s.ok && s.tab != TAB_METERS ? "Load your story first. Then the menu shows the scores." : kAbout[s.row];
        const std::vector<std::string> l = lines(PLAIN, 22, kRowW - 24, about);
        float y = kTop + kHigh - 22 - 29 * static_cast<float>(l.size() - 1);
        for (const std::string& t : l) write(PLAIN, kRowX + 12, y, 22, warn ? kAmber : white(0.87f), t), y += 29;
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
    if (width(BOLD, 26, "HUD") <= 0) return;  // ViceHook has no window of the game yet: the time of the card does not run
    for (Card& c : g_cards) {
        const std::vector<std::string> l = lines(BOLD, 26, kCardW - 64, c.text);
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
        flat(x, c.y, kCardW, h, alpha(kPan[1], 0.95f));
        for (float i = 0; i < 16; i++) flat(x, c.y + h * i / 16, 6, h / 16, c.warn ? kAmber : theme((i + 0.5f) / 16));
        for (size_t i = 0; i < l.size(); i++) put(BOLD, x + 28, c.y + 14 + kCardLine * static_cast<float>(i) + 24, 26, kWhite, l[i]);
    }
    g_alpha = 1;
}

}  // namespace tabs
