// The self-check of HudMeters.cpp. With a folder as argument it also draws the mock-ups into it. The painting is the
// same as in ViceHook's src/overlay.cpp (MIT, (c) 2026 Ethan Aldrich): Direct2D, Segoe UI semibold, 0..1 coordinates.
#undef NDEBUG
#include <cassert>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>

static ID2D1Factory* g_d2d;
static IDWriteFactory* g_dw;
static IWICImagingFactory* g_wic;
static ID2D1RenderTarget* g_rt;
static ID2D1SolidColorBrush* g_brush;

static std::wstring wstr(const char* s) {
    std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), static_cast<int>(w.size()));
    w.pop_back();
    return w;
}
// Every drawn text and panel, in pixels: for the checks of the layout.
struct Box { std::string s; float x0, y0, x1, y1; };
static std::vector<Box> g_texts, g_rects;
static void mockRect(float x, float y, float w, float h, uint32_t c) {
    g_rects.push_back({"", x * g_w, y * g_h, (x + w) * g_w, (y + h) * g_h});
    if (!g_rt) return;
    g_brush->SetColor(D2D1::ColorF(c >> 8, static_cast<float>(c & 0xFF) / 255.f));
    g_rt->FillRectangle(D2D1::RectF(x * g_w, y * g_h, (x + w) * g_w, (y + h) * g_h), g_brush);
}
static void mockText(const char* s, float x, float y, float size, uint32_t c, int align) {
    const std::wstring t = wstr(s);
    const float px = std::max(6.f, size * g_h);
    IDWriteTextFormat* f = nullptr;
    assert(SUCCEEDED(g_dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &f)));
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextLayout* l = nullptr;
    DWRITE_TEXT_METRICS m{};
    assert(SUCCEEDED(g_dw->CreateTextLayout(t.c_str(), static_cast<UINT32>(t.size()), f, 10000, 1000, &l)));
    l->GetMetrics(&m);
    l->Release();
    const float left = x * g_w - (align == 1 ? m.width / 2 : align == 2 ? m.width : 0);
    g_texts.push_back({s, left, y * g_h, left + m.width, y * g_h + m.height});
    if (g_rt) {
        g_brush->SetColor(D2D1::ColorF(c >> 8, static_cast<float>(c & 0xFF) / 255.f));
        f->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
        const float X = x * g_w, Y = y * g_h;
        g_rt->DrawText(t.c_str(), static_cast<UINT32>(t.size()), f, D2D1::RectF(align ? X - g_w : X, Y, align == 2 ? X : X + g_w, Y + px * 2), g_brush);
    }
    f->Release();
}
static std::vector<IWICBitmapSource*> g_pictures;
static void mockImage(int id, float x, float y, float w, float h, float opacity) {
    g_rects.push_back({"", x * g_w, y * g_h, (x + w) * g_w, (y + h) * g_h});
    if (!g_rt) return;
    ID2D1Bitmap* b = nullptr;
    assert(SUCCEEDED(g_rt->CreateBitmapFromWicBitmap(g_pictures[static_cast<size_t>(id)], nullptr, &b)));
    g_rt->DrawBitmap(b, D2D1::RectF(x * g_w, y * g_h, (x + w) * g_w, (y + h) * g_h), opacity);
    b->Release();
}
static void loadPictures(const fs::path& dir) {
    for (int i = 0; i < ICONS; i++) {
        IWICBitmapDecoder* d = nullptr;
        IWICBitmapFrameDecode* f = nullptr;
        IWICFormatConverter* c = nullptr;
        assert(SUCCEEDED(g_wic->CreateDecoderFromFilename((dir / (std::string(kIconFile[i]) + ".png")).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &d)));
        assert(SUCCEEDED(d->GetFrame(0, &f)) && SUCCEEDED(g_wic->CreateFormatConverter(&c)));
        assert(SUCCEEDED(c->Initialize(f, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeMedianCut)));
        f->Release(), d->Release();
        g_icon[i] = i;
        g_pictures.push_back(c);
    }
}
// No text goes over another one or out of the window.
static void checkLayout() {
    for (size_t i = 0; i < g_texts.size(); i++) {
        const Box& a = g_texts[i];
        bool ok = a.x0 >= 0 && a.y0 >= 0 && a.x1 <= g_w && a.y1 <= g_h;
        for (size_t j = i + 1; ok && j < g_texts.size(); j++) {
            const Box& b = g_texts[j];
            const float cut = std::min(a.y1 - a.y0, b.y1 - b.y0) * 0.35f;  // lines have empty space above and below
            if (a.x0 < b.x1 && b.x0 < a.x1 && a.y0 + cut < b.y1 - cut && b.y0 + cut < a.y1 - cut) printf("overlap: \"%s\" and \"%s\"\n", a.s.c_str(), b.s.c_str()), ok = false;
        }
        if (!ok) printf("layout: \"%s\" at %.0f,%.0f to %.0f,%.0f of %.0fx%.0f\n", a.s.c_str(), a.x0, a.y0, a.x1, a.y1, g_w, g_h), fflush(stdout);
        assert(ok);
    }
    for (const Box& r : g_rects) assert(r.x0 >= -1 && r.y0 >= -1 && r.x1 <= g_w + 1 && r.y1 <= g_h + 1);
    g_texts.clear(), g_rects.clear();
}
// A neutral scene: sky, sea and a light street, so that the panels are seen over bright and dark.
static void background() {
    auto band = [](float y0, float y1, UINT32 a, UINT32 b) {
        for (int i = 0; i < 64; i++) {
            const float f = static_cast<float>(i) / 63, y = y0 + (y1 - y0) * static_cast<float>(i) / 64;
            auto mix = [&](int sh) { return (static_cast<float>((a >> sh) & 255) * (1 - f) + static_cast<float>((b >> sh) & 255) * f) / 255; };
            g_brush->SetColor(D2D1::ColorF(mix(16), mix(8), mix(0)));
            g_rt->FillRectangle(D2D1::RectF(0, y * g_h, g_w, y1 * g_h), g_brush);
        }
    };
    band(0, 0.48f, 0x5D7FA8, 0xE9B9A0);
    band(0.48f, 0.62f, 0x47616E, 0x35505C);
    band(0.62f, 1, 0xB9B2A6, 0x8E8880);
}
template <typename F> static void picture(const fs::path& path, int w, int h, F paint) {
    g_w = static_cast<float>(w), g_h = static_cast<float>(h);
    IWICBitmap* bmp = nullptr;
    assert(SUCCEEDED(g_wic->CreateBitmap(static_cast<UINT>(w), static_cast<UINT>(h), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp)));
    assert(SUCCEEDED(g_d2d->CreateWicBitmapRenderTarget(bmp, D2D1::RenderTargetProperties(), &g_rt)));
    g_rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1), &g_brush);
    g_rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    g_rt->BeginDraw();
    background();
    paint();
    assert(SUCCEEDED(g_rt->EndDraw()));
    g_brush->Release(), g_rt->Release(), g_rt = nullptr;
    IWICStream* st = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* fr = nullptr;
    assert(SUCCEEDED(g_wic->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE)));
    assert(SUCCEEDED(g_wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)));
    assert(SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->WriteSource(bmp, nullptr)));
    assert(SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit()));
    fr->Release(), enc->Release(), st->Release(), bmp->Release();
}

static State sample(float jason, float lucia, float rel) {
    State s;
    s.ok = true;
    s.now.v[JASON] = jason, s.now.v[LUCIA] = lucia, s.now.v[REL] = rel;
    s.load = s.now;
    for (int i = 0; i < SCORES; i++) feed(s.meter[i], s.now.v[i], 1000, 6000);
    return s;
}
static void change(State& s, int which, float by) {
    s.now.v[which] += by;
    feed(s.meter[which], s.now.v[which], 10000, 6000);
}
constexpr Ms kAfter = 12000;  // the marker stands still, the change is still shown
// The four levels, then both ends of the scale.
static float endScore(const Scale& s, int i) { return i < LEVELS ? s.jump[i] : i == LEVELS ? s.lo : s.hi; }

// The search for the saves folder, in the test folder T.
static void testSaves(const fs::path& t) {
    fs::remove_all(t);
    const fs::path roaming = t / "roaming", local = t / "local", tail = fs::path("data") / "7952987A" / "saves";
    const auto now = fs::file_time_type::clock::now(), start = now - std::chrono::minutes(5);
    auto save = [&](const fs::path& folder, bool old, const char* slot = "SARC0001") {
        const fs::path f = folder / tail / "1" / slot / "0";
        fs::create_directories(f.parent_path());
        fclose(_wfopen(f.c_str(), L"wb"));
        fs::last_write_time(f, old ? now - std::chrono::hours(1) : now);
    };
    auto find = [&](const fs::path& program, const std::vector<std::wstring>& variables = {}) {
        return writtenSince(savesPlaces(program, variables, {roaming, local}), start);
    };
    auto only = [&](const std::vector<fs::path>& found, const fs::path& folder) { return found.size() == 1 && fs::equivalent(found[0], folder / tail); };
    const fs::path vodka = roaming / "app.skuza.vodka", larp = local / "CNF-Larp-Community", other = local / "NewRunner", program = t / "bin" / "x.exe";
    save(vodka, true), save(larp, true), save(other, true);
    save(larp, false, "settings");
    assert(find(program).empty());  // only old saves; a new settings file is no save
    for (const fs::path& runner : {vodka, larp, other}) save(runner, false), assert(only(find(program), runner)), save(runner, true);
    save(t / "far", false);  // a data folder that only a variable names
    assert(find(program).empty() && only(find(program, {(t / "far").wstring(), L"text"}), t / "far"));
    assert(only(find(program, {(t / "far" / "data").wstring()}), t / "far"));
    save(t, false);  // beside the program, or one folder higher
    assert(only(find(program), t) && only(find(t / "x.exe"), t));
    save(larp, false);
    assert(find(program).size() == 2);
    fs::remove_all(t);
}
static void testPure() {
    // Levels, at the limits that were seen in the game: level 4 at -41.5, level 5 at -38.5.
    const struct { float v; int level; } profile[] = {{-100, 0}, {-71, 0}, {-70.9f, 1}, {-41.5f, 1}, {-41, 1}, {-38.5f, 2}, {-11, 2}, {-10.9f, 3}, {10, 3}};
    for (const auto& t : profile) assert(levelOf(kProfile, t.v) == t.level);
    const struct { float v; int level; } rel[] = {{0, 0}, {20, 0}, {21, 1}, {60, 1}, {61, 2}, {85, 2}, {86, 3}, {100, 3}};
    for (const auto& t : rel) assert(levelOf(g_relScale, t.v) == t.level);
    for (int i = 0; i < LEVELS; i++) assert(levelOf(kProfile, kProfile.jump[i]) == i && levelOf(g_relScale, g_relScale.jump[i]) == i);
    assert(fraction(kProfile, -100) == 0 && fraction(kProfile, 10) == 1 && fraction(kProfile, -45) == 0.5f && fraction(kProfile, 999) == 1);
    assert(stepScore(kProfile, -47.1f, 1) == -47 && stepScore(kProfile, -47.1f, -1) == -48 && stepScore(kProfile, -47, 1) == -46 && stepScore(kProfile, -47, -1) == -48);
    assert(stepScore(kProfile, 10, 1) == 10 && stepScore(kProfile, -100, -1) == -100 && stepScore(g_relScale, 100, 1) == 100);
    assert(stepLevel(kProfile, -47.1f, 1) == -25 && stepLevel(kProfile, -47.1f, -1) == -85 && stepLevel(kProfile, 5, 1) == 5 && stepLevel(g_relScale, 100, -1) == 61);
    assert(goodLimits(21, 61, 86) && !goodLimits(0, 0, 0) && !goodLimits(61, 21, 86) && !goodLimits(21, 61, 100));
    assert(number(3, true) == "+3" && number(1.1f, true) == "+1.1" && number(-5, true) == "\xE2\x88\x92" "5" && number(-47.1f, false) == "\xE2\x88\x92" "47" && number(-0.3f, false) == "0");

    // The icons: levels and warnings of the profile, then the hearts.
    assert(iconOf(JASON, 0, 0) == 0 && iconOf(LUCIA, 3, 0) == 3 && iconOf(JASON, 0, 1) == 4 && iconOf(JASON, 0, 3) == 6 && iconOf(REL, 0, 0) == 7 && iconOf(REL, 3, 0) == ICONS - 1);

    assert(simple(number(-47, false)) == "-47" && simple("\xE2\x80\xB9 a \xE2\x80\xBA") == "< a >");

    // Changes: the first reading is silent, small noise is ignored, changes add up while the meter is on the screen.
    Meter m;
    feed(m, 95, 1000, 6000);
    assert(m.known && m.value == 95 && opacity(m, DYNAMIC, 1000, false) == 0 && opacity(m, ON, 1000, false) == 1 && opacity(m, OFF, 1000, true) == 0);
    feed(m, 95.01f, 2000, 6000);
    assert(m.until == 0);
    feed(m, 96, 3000, 6000);
    assert(m.delta == 1 && shownValue(m, 3000) == 95 && shownValue(m, 3000 + kGlide) == 96);
    assert(opacity(m, DYNAMIC, 4000, false) == 1 && opacity(m, DYNAMIC, 8900, false) < 1 && opacity(m, DYNAMIC, 9000, false) == 0);
    feed(m, 98, 5000, 6000);
    assert(m.delta == 3 && m.until == 11000);
    feed(m, 93, 20000, 6000);
    assert(m.delta == -5);
    assert(flashOf(m, 20000) == 0 && flashOf(m, 20000 + kPulse / 2) > 0.99f && flashOf(m, 20000 + kFlash) == 0 && flashOf(Meter{}, 100) == 0);
    assert(blend(0x102030FF, 0xF0E0D0FF, 0) == 0x102030FF && blend(0x102030FF, 0xF0E0D0FF, 1) == 0xF0E0D0FF);

    // The slide: up at once, no way back for a short gap, and then down.
    Room room;
    assert(lift(room, 0) == 0);
    makeRoom(room, 120, 10000);
    assert(room.to == 120 && lift(room, 10000) == 0 && lift(room, 10000 + kSlide / 2) > 60 && lift(room, 10000 + kSlide) == 120);
    makeRoom(room, 120, 11000), makeRoom(room, 0, 11100);
    assert(room.to == 120);
    makeRoom(room, 0, 11000 + kSlideWait);
    assert(room.to == 0 && lift(room, 11000 + kSlideWait) == 120 && lift(room, 11000 + kSlideWait + kSlide) == 0);
    makeRoom(room, 120, 11000 + kSlideWait + 60);  // in the middle of the way down: no jump
    assert(std::fabs(lift(room, 11000 + kSlideWait + 60) - room.from) < 0.001f && room.from > 0 && room.from < 120);
    makeRoom(room, 210, 12000);  // from one menu to the other
    assert(lift(room, 12000) == 120 && lift(room, 12000 + kSlide) == 210);

    // Settings.
    assert(pick(" Dynamic ; text", kModes, MODES, OFF) == DYNAMIC && pick("what", kModes, MODES, ON) == ON && pick("top center", kCorners, CORNERS, 0) == TOP_CENTER);
    assert(keyOf("F12", 1) == VK_F12 && keyOf("k", 1) == 'K' && keyOf("0x7B", 1) == VK_F12 && keyOf("none", 1) == 0 && keyOf("F99", 1) == 1 && keyOf("f", 1) == 'F' && keyOf("", 1) == 1);
    assert(padOf("RB+LS", 1) == 0x0240 && padOf(" lb + View ", 1) == 0x0120 && padOf("none", 1) == 0 && padOf("RB+what", 1) == 1 && padOf("", 1) == 1);
    wchar_t dir[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    const fs::path ini = fs::path(dir) / L"HudMeters-selftest.ini";
    DeleteFileW(ini.c_str());
    Settings s = loadSettings(ini);  // makes the file; it must give the same values as no file
    const Settings d;
    assert(fs::exists(ini) && s.profile == d.profile && s.relationship == d.relationship && s.characters == d.characters && s.position == d.position);
    assert(s.size == d.size && s.flash == d.flash && s.seconds == d.seconds && s.key == d.key && s.pad == d.pad && s.backup);
    s.profile = ON, s.relationship = OFF, s.characters = 1, s.position = TOP_CENTER, s.size = 3, s.flash = 0, s.lock[LUCIA] = 1;
    saveSettings(ini, s);
    WritePrivateProfileStringW(L"HudMeters", L"seconds", L"99", ini.c_str());
    WritePrivateProfileStringW(L"HudMeters", L"backup", L"0", ini.c_str());
    const Settings r = loadSettings(ini);
    assert(r.profile == ON && r.relationship == OFF && r.characters == 1 && r.position == TOP_CENTER && r.size == 3 && r.flash == 0 && !r.lock[JASON] && r.lock[LUCIA] && !r.lock[REL] && r.seconds == 30 && !r.backup && r.key == VK_F12);
    DeleteFileW(ini.c_str());

    testSaves(fs::path(dir) / L"HudMeters-selftest");

    // The menu.
    assert(repeatDelay(0) > repeatDelay(5000));
    State st = sample(-47.1f, -50.6f, 100);
    st.row = R_PROFILE;
    menuKey(st, K_RIGHT, false, 1), menuKey(st, K_RIGHT, true, 2);
    assert(st.edit.on[JASON] && st.edit.v[JASON] == -46 && !st.edit.on[LUCIA] && st.edit.at == 2 && st.now.v[JASON] == -47.1f);
    st.row = R_REL_LEVEL;
    menuKey(st, K_LEFT, false, 3);
    assert(st.edit.on[REL] && st.edit.v[REL] == 61);
    menuKey(st, K_LEFT, true, 3);  // a held key does not run through the levels
    assert(st.edit.v[REL] == 61);
    st.row = R_REL_LOCK;
    assert(menuKey(st, K_RIGHT, false, 3) && st.set.lock[REL] && st.hold[REL] == 100 && !st.set.lock[JASON] && !menuKey(st, K_RIGHT, true, 3));
    assert(menuKey(st, K_LEFT, false, 3) && !st.set.lock[REL]);
    st.row = R_UNDO;
    menuKey(st, K_OK, false, 4);
    assert(!st.edit.any() && !st.status.empty());
    st.now.v[REL] = 40;
    menuKey(st, K_OK, false, 4);
    assert(st.edit.on[REL] && st.edit.v[REL] == 100 && !st.edit.on[JASON]);
    st.edit = Edit{}, st.now.locked = true, st.now.warning[JASON] = 3;
    menuKey(st, K_OK, false, 5);
    st.row = R_REL, menuKey(st, K_LEFT, false, 5);
    st.row = R_PROFILE, menuKey(st, K_LEFT, false, 5);
    assert(!st.edit.any() && levelName(st.now, JASON, -100) == "Irredeemable");
    st.ok = false, st.row = R_REL, menuKey(st, K_LEFT, false, 5);
    assert(!st.edit.any());
    st.row = R_SIZE;
    assert(menuKey(st, K_RIGHT, false, 6) && st.set.size == 2 && !menuKey(st, K_RIGHT, true, 6) && st.set.size == 2);
    st.row = R_FLASH;
    assert(menuKey(st, K_RIGHT, false, 6) && st.set.flash == 0 && menuKey(st, K_LEFT, false, 6) && st.set.flash == 1);
    menuKey(st, K_DOWN, true, 7);
    assert(st.row == ROWS - 1);
    menuKey(st, K_DOWN, false, 7);
    assert(st.row == 0);
}

// Every level, position and size, at five window sizes: no text over another one, nothing out of the window.
static void testLayout() {
    const int sizes[][2] = {{1920, 1080}, {3840, 2160}, {3440, 1440}, {1280, 720}, {1280, 1024}};
    for (const auto& z : sizes) {
        g_w = static_cast<float>(z[0]), g_h = static_cast<float>(z[1]);
        for (int corner = 0; corner < CORNERS; corner++)
            for (int size = 0; size < SIZES; size++)
                for (int i = 0; i <= LEVELS + 1; i++) {
                    State s = sample(endScore(kProfile, i), endScore(kProfile, i), endScore(g_relScale, i));
                    s.set.profile = s.set.relationship = ON, s.set.characters = 1, s.set.position = corner, s.set.size = size;
                    s.now.warning[LUCIA] = i % 4;
                    s.now.locked = i == 2;
                    s.set.lock[JASON] = s.set.lock[LUCIA] = s.set.lock[REL] = 1;  // the longest texts
                    for (Meter& m : s.meter) m.delta = i % 2 ? -10.5f : 10.5f, m.until = 99999;
                    drawMeters(s, kAfter);
                    checkLayout();
                    s.room.to = kPartnerRoom;
                    drawMeters(s, kAfter);
                    checkLayout();
                    s.room.to = 0;
                    if (g_w / g_h < 1.5f) continue;
                    s.open = true;  // the menu and the meters side by side
                    for (s.row = 0; s.row < ROWS; s.row += 2) {
                        s.status = i == 1 ? "Nothing changed. More than one saves folder is in use. Write yours after \"saves=\" in HudMeters.ini." : i == 2 ? frozenText(REL) : "";
                        drawMeters(s, kAfter), drawMenu(s);
                        checkLayout();
                    }
                }
    }
}

static void mockups(const fs::path& dir) {
    State s = sample(-41.5f, -43.2f, 95);
    change(s, JASON, 3), change(s, REL, -5);
    picture(dir / L"1-meters-dynamic.png", 1920, 1080, [&] { drawMeters(s, kAfter); });
    s.open = true, s.row = R_PROFILE_LEVEL;
    s.set.lock[JASON] = 1;
    picture(dir / L"2-menu.png", 1920, 1080, [&] { drawMeters(s, kAfter), drawMenu(s); });
    State b = sample(-47.1f, -50.6f, 70);
    b.set.profile = b.set.relationship = ON, b.set.characters = 1, b.set.position = TOP_LEFT;
    picture(dir / L"3-both-always-on-left.png", 1920, 1080, [&] { drawMeters(b, kAfter); });
    b.open = true, b.now.locked = true, b.row = R_REL, b.status = frozenText(REL);
    picture(dir / L"4-menu-right-locked.png", 1920, 1080, [&] { drawMeters(b, kAfter), drawMenu(b); });
    picture(dir / L"5-all-levels.png", 1920, 1080, [&] {
        for (int i = 0; i < LEVELS + 2; i++) {
            State a = sample(endScore(kProfile, i), endScore(kProfile, i), endScore(g_relScale, i));
            if (i == 1 || i == 3) change(a, LUCIA, 6.5f), change(a, REL, i == 1 ? 12.0f : -4.0f);
            a.now.warning[LUCIA] = i == LEVELS ? 3 : i == 0 ? 2 : 0;
            const float y = 80 + static_cast<float>(i) * 150;
            drawMeter(a, LUCIA, 200, y, 1.25f, kAfter), drawMeter(a, REL, 720, y, 1.25f, kAfter), drawMeter(a, REL, 1260, y, 0.8f, kAfter);
        }
    });
    State up = sample(-50, -50, 70), down = up;
    change(up, JASON, 6), change(up, REL, 8), change(down, JASON, -6), change(down, REL, -8);
    picture(dir / L"7-flash.png", 1920, 1080, [&] {  // without a flash, half way, at the top of a pulse
        const Ms at[3] = {10000 + kFlash, 10000 + kPulse + kPulse / 4, 10000 + kPulse + kPulse / 2};
        for (int i = 0; i < 3; i++) {
            const float y = 200 + static_cast<float>(i) * 170;
            drawMeter(up, JASON, 60, y, 1.2f, at[i]), drawMeter(up, REL, 510, y, 1.2f, at[i]);
            drawMeter(down, JASON, 990, y, 1.2f, at[i]), drawMeter(down, REL, 1440, y, 1.2f, at[i]);
        }
    });
    State one = sample(-58, -58, 88);
    change(one, REL, 3);
    picture(dir / L"8-one-meter.png", 1280, 1080, [&] { drawMeter(one, REL, 100, 300, 3, kAfter); });
    State u = sample(-12, -30, 60);
    change(u, JASON, 4), change(u, REL, 2);
    u.set.position = TOP_CENTER;
    picture(dir / L"6-ultrawide-top-center.png", 3440, 1440, [&] { drawMeters(u, kAfter); });
}

int wmain(int argc, wchar_t** argv) {
    assert(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
    assert(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d)));
    assert(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&g_dw))));
    assert(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic))));
    vhRect = mockRect, vhText = mockText, vhImage = mockImage;
    testPure();
    testLayout();
    if (argc > 2) loadPictures(argv[2]), testLayout();  // once more with the icons
    if (argc > 1) fs::create_directories(argv[1]), mockups(argv[1]);
    puts("self-check passed");
    return 0;
}
