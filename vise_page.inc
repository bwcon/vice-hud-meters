// A page in VISE Menu, if that menu is there: Extensions & Custom Menus, HUD Meters. It has the same functions as our
// own menu. VISE Menu calls back on its own thread, so a callback only puts the press in a list for the script thread.

// The table of vise-menu.asi (menu extension ABI 1.2), as docs and SDK of github.com/letilav0/VISE (MIT) describe it.
using VmHandle = uint64_t;
struct VmExt {
    uint32_t size;
    uint16_t major, minor;
    int (*registerSubmenu)(const char* page, const char* title, const char* about, VmHandle*);
    int (*unregisterSubmenu)(VmHandle);
    int (*registerAction)(const char* page, const char* label, const char* about, void (*)(void*), void*, VmHandle*);
    int (*registerToggle)(const char* page, const char* label, const char* about, int32_t, void (*)(void*, int32_t), void*, VmHandle*);
    int (*unregisterItem)(VmHandle);
    int (*setToggle)(VmHandle, int32_t);
    int32_t (*isOpen)();
    int (*registerInt)(const char* page, const char* label, const char* about, int32_t value, int32_t lo, int32_t hi, int32_t step,
                       void (*)(void*, int32_t), void*, VmHandle*);
    void* registerFloat;
    int (*registerList)(const char* page, const char* label, const char* about, const char* const* names, uint32_t count, int32_t index,
                        void (*)(void*, int32_t), void*, VmHandle*);
    int (*registerHeader)(const char* page, const char* label, VmHandle*);
    int (*setInt)(VmHandle, int32_t);
    void* setFloat;
    int (*setList)(VmHandle, int32_t);
    int (*registerInfo)(const char* page, const char* label, const char* text, VmHandle*);
    int (*setInfo)(VmHandle, const char* text);
};

enum VmRow { V_INFO, V_JASON, V_JASON_LEVEL, V_JASON_LOCK, V_LUCIA, V_LUCIA_LEVEL, V_LUCIA_LOCK, V_REL, V_REL_LEVEL, V_REL_LOCK, V_UNDO,
             V_M_PROFILE, V_M_REL, V_M_WHO, V_POSITION, V_SIZE, V_FLASH, V_RULER, V_GLASS, V_ROWS };
static const VmExt* g_vm;             // the menu that has our page now
static VmHandle g_vmPage, g_vmRow[V_ROWS];
static int32_t g_vmShown[V_ROWS];     // what the menu shows now
static std::string g_vmInfo;
struct VmPress { int row; int32_t value; };
static SRWLOCK g_vmLock = SRWLOCK_INIT;
static std::vector<VmPress> g_vmPresses;

static void vmPress(void* row, int32_t value) {
    AcquireSRWLockExclusive(&g_vmLock);
    if (g_vmPresses.size() < 256) g_vmPresses.push_back({static_cast<int>(reinterpret_cast<intptr_t>(row)), value});
    ReleaseSRWLockExclusive(&g_vmLock);
}
static void vmUndo(void* row) { vmPress(row, 1); }

static const VmExt* findViseMenu() {
    const HMODULE menu = GetModuleHandleW(L"vise-menu.asi");
    const auto get = menu ? reinterpret_cast<const VmExt* (*)()>(GetProcAddress(menu, "vise_menu_get_ext_v1")) : nullptr;
    const VmExt* e = get ? get() : nullptr;
    return e && e->size >= sizeof(VmExt) && e->major == 1 ? e : nullptr;  // an older menu has no number rows: no page
}
static bool viseMenuOpen() { return g_vm && g_vm->isOpen && g_vm->isOpen(); }
static int vmScore(int row) { return (row - V_JASON) / 3; }  // for V_JASON to V_REL_LOCK: JASON, LUCIA or REL
static int* vmSetting(int row) {
    Settings& s = g_s.set;
    int* const all[] = {&s.profile, &s.relationship, &s.characters, &s.position, &s.size, &s.flash, &s.ruler, &s.glass};
    return row >= V_M_PROFILE && row < V_ROWS ? all[row - V_M_PROFILE] : nullptr;
}
static int32_t vmValue(int row) {
    if (const int* setting = vmSetting(row)) return *setting;
    if (row < V_JASON || row > V_REL_LOCK) return 0;
    const int which = vmScore(row);
    const float v = wanted(g_s, which);
    switch ((row - V_JASON) % 3) {
        case 0: return static_cast<int32_t>(std::lround(v));
        case 1: return levelOf(scaleOf(which), v);
    }
    return g_s.set.lock[which];
}
static std::string vmInfo() {
    if (!g_s.ok) return "Load your story first";
    if (!g_s.status.empty()) return g_s.status.substr(0, 119);
    return g_s.now.locked ? "The story locked the relationship" : "Your next save keeps a change";
}
static void vmRemove() {
    if (g_vm && findViseMenu() == g_vm) g_vm->unregisterSubmenu(g_vmPage);  // with all its rows
    g_vm = nullptr;
}
static bool vmAdd(const VmExt* e) {
    static const char* const page = "hud_meters";
    static const char* const offOn[] = {"Off", "On"};
    static const char* const modes[] = {"Off", "On", "Dynamic"};
    static const char* const who[] = {"Current character", "Jason and Lucia"};
    static const char* const corners[] = {"Top left", "Top center", "Top right", "Bottom left", "Bottom right"};
    static const char* const sizes[] = {"Small", "Medium", "Large", "Huge"};
    static const char* const scores[SCORES][3] = {{"Jason: profile", "Jason: level", "Jason: lock"},
                                                  {"Lucia: profile", "Lucia: level", "Lucia: lock"},
                                                  {"Relationship", "Relationship level", "Relationship lock"}};
    if (e->registerSubmenu(page, "HUD Meters", "The criminal profiles and the relationship: meters, scores and locks.", &g_vmPage)) return false;
    g_vm = e;
    for (int i = 0; i < V_ROWS; i++) g_vmRow[i] = 0, g_vmShown[i] = vmValue(i);
    VmHandle head = 0;
    bool ok = true;
    auto user = [](int row) { return reinterpret_cast<void*>(static_cast<intptr_t>(row)); };
    auto list = [&](int row, const char* label, const char* about, const char* const* names, int count) {
        ok &= !e->registerList(page, label, about, names, static_cast<uint32_t>(count), g_vmShown[row], vmPress, user(row), &g_vmRow[row]);
    };
    g_vmInfo = vmInfo();
    ok &= !e->registerInfo(page, "HUD Meters", g_vmInfo.c_str(), &g_vmRow[V_INFO]);
    for (int i = 0; i < SCORES; i++) {
        const Scale& s = scaleOf(i);
        const int row = V_JASON + i * 3;
        ok &= !e->registerHeader(page, i == REL ? "Jason and Lucia" : i == JASON ? "Criminal profile: Jason" : "Criminal profile: Lucia", &head);
        ok &= !e->registerInt(page, scores[i][0], "The score. Your next save keeps a change.", g_vmShown[row], static_cast<int32_t>(s.lo),
                              static_cast<int32_t>(s.hi), 1, vmPress, user(row), &g_vmRow[row]);
        list(row + 1, scores[i][1], "Jump to a level.", s.name, LEVELS);
        ok &= !e->registerToggle(page, scores[i][2], "Hold this score, so that the game does not change it.", g_vmShown[row + 2], vmPress, user(row + 2),
                                 &g_vmRow[row + 2]);
    }
    ok &= !e->registerAction(page, "Undo: back to the scores at load", "Brings back the scores from the moment you loaded the save.", vmUndo, user(V_UNDO),
                             &g_vmRow[V_UNDO]);
    ok &= !e->registerHeader(page, "Meters on the screen", &head);
    list(V_M_PROFILE, "Profile meter", "Dynamic: only for a few seconds when the score changes.", modes, MODES);
    list(V_M_REL, "Relationship meter", "Dynamic: only for a few seconds when the score changes.", modes, MODES);
    list(V_M_WHO, "Show profile of", "Whose profile meter is on the screen.", who, 2);
    list(V_POSITION, "Position", "The place of the meters.", corners, CORNERS);
    list(V_SIZE, "Size", "The size of the meters.", sizes, SIZES);
    list(V_FLASH, "Flash on a change", "The bar flashes green or red after a change.", offOn, 2);
    list(V_RULER, "Ruler", "The notches on the bars, one for each point.", offOn, 2);
    list(V_GLASS, "Transparency", "How much of the game you see through the meters.", kGlass, GLASS);
    if (!ok) vmRemove();
    return ok;
}
// A press on the page, on the script thread. True when a setting changed.
static bool vmApply(const VmPress& p, Ms now) {
    g_s.status.clear();
    if (int* setting = vmSetting(p.row)) return *setting = p.value, true;
    if (!g_s.ok) return false;
    if (p.row == V_UNDO) {
        const int row = g_s.row;
        g_s.row = R_UNDO;
        menuKey(g_s, K_OK, false, now);
        g_s.row = row;
        return false;
    }
    const int which = vmScore(p.row);
    if (frozen(g_s.now, which)) return g_s.status = frozenText(which), false;
    const Scale& s = scaleOf(which);
    switch ((p.row - V_JASON) % 3) {
        case 0: ask(g_s, which, static_cast<float>(p.value), now); return false;
        case 1: ask(g_s, which, s.jump[std::min(LEVELS - 1, std::max(0, static_cast<int>(p.value)))], now); return false;
    }
    g_s.set.lock[which] = p.value != 0;
    g_s.hold[which] = g_s.now.v[which];
    return true;
}
// Each frame: the presses. Four times per second: our page, and the values that it shows.
static bool visePage(Ms now) {
    std::vector<VmPress> presses;
    AcquireSRWLockExclusive(&g_vmLock);
    presses.swap(g_vmPresses);
    ReleaseSRWLockExclusive(&g_vmLock);
    bool changed = false;
    for (const VmPress& p : presses) {
        g_vmShown[p.row] = p.row == V_UNDO ? 0 : p.value;  // the menu already shows the new value
        changed |= vmApply(p, now);
    }
    static Ms next = 0;
    if (now < next && presses.empty()) return changed;
    next = now + 250;
    const VmExt* e = findViseMenu();
    if (g_vm != e) {
        g_vm = nullptr;  // the menu is gone, or it is a new one
        static Ms retry = 0;
        if (!e || now < retry) return changed;
        retry = now + 5000;
        logf(vmAdd(e) ? "page added to VISE Menu" : "VISE Menu did not take the page");
        return changed;
    }
    if (!e) return changed;
    bool ok = true;
    for (int i = V_JASON; i < V_ROWS; i++) {
        const int32_t v = vmValue(i);
        if (i == V_UNDO || v == g_vmShown[i]) continue;
        const int kind = i <= V_REL_LOCK ? (i - V_JASON) % 3 : 1;
        ok &= !(kind == 0 ? e->setInt : kind == 1 ? e->setList : e->setToggle)(g_vmRow[i], v);
        g_vmShown[i] = v;
    }
    if (const std::string info = vmInfo(); info != g_vmInfo) ok &= !e->setInfo(g_vmRow[V_INFO], info.c_str()), g_vmInfo = info;
    if (!ok) vmRemove();  // the menu started again and lost the rows
    return changed;
}
