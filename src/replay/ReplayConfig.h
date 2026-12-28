#pragma once

#include <cstdint>
#include <windows.h>

struct ReplayConfig {
    float speed = 1.0f;
    bool random_seed = true;
    std::uint32_t seed = 0;
    bool toggle_hotkey_enabled = true;
    int toggle_key = 0x75;       // F6
    bool auto_arm = true;        // arm automatically once Minecraft (javaw.exe) is detected
    bool inventory_hotkey_enabled = true;
    int inventory_key = 'R';
    bool dry_run = false;
    bool right_click = false;

    float jitter_ms = 0.0f;

    bool wave_enabled = false;
    float wave_cps_base = 8.0f;
    bool exhaust_enabled = false;

    // Hide / Show window
    bool hide_hotkey_enabled = true;
    int  hide_key            = VK_INSERT;  // default INSERT
};

