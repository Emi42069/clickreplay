#pragma once

#include "Preferences.h"
#include "replay/ReplayConfig.h"
#include "recording/RecordingConfig.h"

namespace preferences {
inline bool save_hotkeys(const ReplayConfig& r, const RecordingConfig& c) {
    auto entry = [](int key, bool enabled) { return nlohmann::json{{"key", key}, {"enabled", enabled}}; };
    return write(L"Hotkeys", {
        {"replay", entry(r.toggle_key, r.toggle_hotkey_enabled)},
        {"inventory", entry(r.inventory_key, r.inventory_hotkey_enabled)},
        {"record", entry(c.toggle_key, c.toggle_hotkey_enabled)},
        {"window", entry(r.hide_key, r.hide_hotkey_enabled)},
        {"auto_arm", r.auto_arm}
    });
}

inline void load_hotkeys(ReplayConfig& r, RecordingConfig& c) {
    auto j = read(L"Hotkeys", directory() / L"hotkeys.json");
    auto read = [&](const char* name, int& key, bool& enabled) {
        auto row = j.find(name);
        if (row == j.end() || !row->is_object()) return;
        auto k = row->find("key"), on = row->find("enabled");
        if (k != row->end() && k->is_number_integer() && *k >= 1 && *k <= 254) key = k->get<int>();
        if (on != row->end() && on->is_boolean()) enabled = on->get<bool>();
    };
    if (!j.is_object()) return;
    read("replay", r.toggle_key, r.toggle_hotkey_enabled);
    read("inventory", r.inventory_key, r.inventory_hotkey_enabled);
    read("record", c.toggle_key, c.toggle_hotkey_enabled);
    read("window", r.hide_key, r.hide_hotkey_enabled);
    auto auto_arm = j.find("auto_arm");
    if (auto_arm != j.end() && auto_arm->is_boolean()) r.auto_arm = auto_arm->get<bool>();
}
}

