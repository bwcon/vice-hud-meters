// vise-menu.asi for the test: the real page registry of VISE Menu, without the menu around it.
#include "plugin_menu_registry.hpp"
#include <cstring>

static const vise_menu::ExtItemSnapshot* find(const char* label) {
    static std::vector<vise_menu::ExtItemSnapshot> items;
    items = vise_menu::global_plugin_menu_registry().snapshot_items("hud_meters");
    for (const auto& i : items)
        if (i.label == label) return &i;
    return nullptr;
}
extern "C" {
VISE_PLUGIN_EXPORT const vise_menu_ext_v1* VISE_CALL vise_menu_get_ext_v1(void) { return vise_menu::global_plugin_menu_ext_v1(); }
VISE_PLUGIN_EXPORT int testRows() { return static_cast<int>(vise_menu::global_plugin_menu_registry().snapshot_items("hud_meters").size()); }
VISE_PLUGIN_EXPORT int testPages() { return static_cast<int>(vise_menu::global_plugin_menu_registry().submenu_count()); }
// The value that the menu shows, and a press of the player.
VISE_PLUGIN_EXPORT int testValue(const char* label) {
    const auto* i = find(label);
    return !i ? -999 : i->kind == vise_menu::ExtItemKind::Toggle ? i->toggle_state : i->int_value;
}
VISE_PLUGIN_EXPORT int testInfo(const char* text) { const auto* i = find("HUD Meters"); return i && i->info_text == text; }
VISE_PLUGIN_EXPORT int testPress(const char* label, int value) {
    const auto* i = find(label);
    if (!i) return 0;
    auto& r = vise_menu::global_plugin_menu_registry();
    // As VISE Menu does it: it stores the new value first, and then it calls the plugin.
    if (i->kind == vise_menu::ExtItemKind::Int) r.set_int(i->handle, value);
    if (i->kind == vise_menu::ExtItemKind::List) r.set_list_index(i->handle, value);
    return i->kind == vise_menu::ExtItemKind::Action ? r.invoke_action(i->handle)
           : i->kind == vise_menu::ExtItemKind::Toggle ? r.invoke_toggle(i->handle, value != 0) : r.notify_int(i->handle, value);
}
}
