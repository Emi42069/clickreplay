#include "SettingsPage.h"

#include "../AppState.h"
#include "../input/Input.h"
#include "../replay/ReplaySnapshot.h"
#include "imgui.h"

#include <string>


void draw_settings_page(AppState& app,
                         bool& capture_toggle_hotkey,
                         bool& capture_inventory_hotkey,
                         bool& capture_recording_hotkey,
                         bool& capture_hide_hotkey) {
    const bool lmb_running = app.replay.snapshot().status != ReplayStatus::stopped;
    const bool rmb_running = app.replay_right.snapshot().status != ReplayStatus::stopped;
    const bool running = lmb_running || rmb_running;

    ImGui::Text("Settings");
    ImGui::SameLine();
    ImGui::TextDisabled("/ replay configuration");
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextDisabled("Changes apply to the next replay.");
    if (running) ImGui::BeginDisabled();

    ImGui::Text("Playback");
    ImGui::SetNextItemWidth(300);
    ImGui::SliderFloat("Speed", &app.config.speed, 0.1f, 10.0f, "%.2fx");
    ImGui::Checkbox("Dry run (does not send clicks)", &app.config.dry_run);
    if (ImGui::Checkbox("Auto-arm when Minecraft is detected", &app.config.auto_arm))
        app.save_hotkeys();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Replay arms itself as soon as the Minecraft window (javaw.exe) is in the foreground.\nPress the replay toggle key to pause or resume.");
    ImGui::SliderFloat("Jitter", &app.config.jitter_ms, 0.0f, 20.0f, "+-%.1f ms");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Adds random variation to the interval. 0 disables it.\nDisabled automatically when the wave randomizer is enabled.");

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::Text("Wave randomizer");
    ImGui::TextDisabled("Three overlapping smoothers (slow/medium/fast) modulate the rate");
    ImGui::TextDisabled("con autocorrelazione temporale. Off di default.");
    ImGui::Checkbox("Enable wave randomizer", &app.config.wave_enabled);
    if (app.config.wave_enabled) {
        ImGui::SetNextItemWidth(220);
        ImGui::SliderFloat("CPS base##wave", &app.config.wave_cps_base, 2.0f, 20.0f, "%.1f CPS");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Target CPS around which the waves oscillate.\nRecommended: match the dataset's average CPS.");
        ImGui::Checkbox("Exhaust pattern", &app.config.exhaust_enabled);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Every ~300s, adds 1-3 clicks slowed by an extra 20-30ms\nto simulate hand fatigue.");
    } else {
        app.config.exhaust_enabled = false;
    }

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::Text("Seed");
    ImGui::Checkbox("Random seed", &app.config.random_seed);
    ImGui::BeginDisabled(app.config.random_seed);
    ImGui::SetNextItemWidth(250);
    ImGui::InputScalar("Manual seed", ImGuiDataType_U32, &app.config.seed);
    ImGui::EndDisabled();

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::Text("Keyboard shortcuts");
    ImGui::TextDisabled("Select a key to change it. Esc cancels.");
    if (ImGui::BeginTable("shortcuts", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthFixed, 140);
        ImGui::TableSetupColumn("Enabled", ImGuiTableColumnFlags_WidthFixed, 72);
        ImGui::TableHeadersRow();
        auto row = [&](const char* name, bool& enabled, int key, bool& capture) {
            ImGui::PushID(name);
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(name);
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!enabled);
            if (ImGui::Button(capture ? "Press a key..." : Input::key_name(key), ImVec2(-1, 0))) {
                capture_toggle_hotkey = capture_inventory_hotkey = capture_recording_hotkey = capture_hide_hotkey = false;
                capture = true;
            }
            ImGui::EndDisabled();
            ImGui::TableNextColumn();
            if (ImGui::Checkbox("##enabled", &enabled)) {
                capture = false;
                app.save_hotkeys();
            }
            ImGui::PopID();
        };
        row("Replay toggle", app.config.toggle_hotkey_enabled, app.config.toggle_key, capture_toggle_hotkey);
        row("Inventory pause", app.config.inventory_hotkey_enabled, app.config.inventory_key, capture_inventory_hotkey);
        row("Recording toggle", app.recording_config.toggle_hotkey_enabled, app.recording_config.toggle_key, capture_recording_hotkey);
        row("Hide / Show", app.config.hide_hotkey_enabled, app.config.hide_key, capture_hide_hotkey);
        ImGui::EndTable();
    }
    if (!app.hotkey_status.empty()) ImGui::TextDisabled("%s", app.hotkey_status.c_str());
    if (running) ImGui::EndDisabled();

    ImGui::Spacing();
    ImGui::TextDisabled("Hold LMB for left clicks, RMB for right clicks. Both run in parallel.");
    ImGui::TextDisabled("Clicks are sent only when javaw.exe is the foreground window.");

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::Text("Timing");
    ImGui::TextDisabled("CSV intervals are the target time between DOWN events.");
    ImGui::TextDisabled("The scheduler uses absolute deadlines to avoid cumulative drift.");
    ImGui::TextDisabled("Actual CPS is calculated from measured DOWN-to-DOWN intervals.");
}

