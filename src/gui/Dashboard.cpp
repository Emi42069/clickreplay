#include "Dashboard.h"

#include "../AppState.h"
#include "../input/Input.h"
#include "../replay/ReplaySnapshot.h"
#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <cstddef>
#include <string>
#include <vector>

namespace {
void draw_stat_card(const char* title, const char* value,
                    const char* subtitle, float width) {
    ImGui::BeginChild(title, ImVec2(width, 100), true);
    ImGui::TextDisabled("%s", title);
    ImGui::Spacing();
    ImGui::Text("%s", value);
    ImGui::TextDisabled("%s", subtitle);
    ImGui::EndChild();
}

const char* status_text(ReplayStatus status) {
    switch (status) {
    case ReplayStatus::stopped:          return "IDLE";
    case ReplayStatus::disarmed:         return "DISARMED";
    case ReplayStatus::paused:           return "PAUSED";
    case ReplayStatus::active:           return "ACTIVE";
    case ReplayStatus::inventory_paused: return "INV PAUSED";
    }
    return "UNKNOWN";
}

void draw_next_click(const char* id, const ReplaySnapshot& replay) {
    ImGui::BeginChild(id, ImVec2(0, 120), true);
    ImGui::TextDisabled("NEXT CLICK");

    if (replay.status != ReplayStatus::active || replay.next_click_ms <= 0) {
        ImGui::Text("--");
        ImGui::TextDisabled("Replay paused");
        ImGui::EndChild();
        return;
    }

    ImGui::Text("%.3f s", replay.next_click_ms / 1000.0);

    const long long interval = std::max(1LL, replay.current_interval_ms);
    const float progress = 1.0f -
        static_cast<float>(replay.next_click_ms) / static_cast<float>(interval);
    ImGui::ProgressBar(std::clamp(progress, 0.0f, 1.0f), ImVec2(-1, 10), "");
    ImGui::EndChild();
}

void draw_engine_section(AppState& app,
                         const char* tab_label,
                         ReplayEngine& engine,
                         Dataset& dataset,
                         Statistics& stats,
                         bool is_right) {
    const ReplaySnapshot replay = engine.snapshot();
    const bool running = replay.status != ReplayStatus::stopped;
    const bool recording = is_right
        ? app.recorder_right.snapshot().status == RecordingStatus::recording
        : app.recorder.snapshot().status == RecordingStatus::recording;

    const std::size_t total = replay.dataset_size;

    char clicks[64], speed[32], actual_cps[32];
    std::snprintf(clicks,     sizeof(clicks),     "%zu / %zu", replay.current_index, total);
    std::snprintf(speed,      sizeof(speed),      "%.2fx",     replay.speed);
    std::snprintf(actual_cps, sizeof(actual_cps), "%.2f",      replay.actual_cps);

    draw_stat_card("STATUS",     status_text(replay.status), running ? "Engine running" : "Ready", 160);
    ImGui::SameLine();
    draw_stat_card("CLICKS",     clicks,     "Dataset progress", 160);
    ImGui::SameLine();
    draw_stat_card("SPEED",      speed,      "Playback speed",   160);
    ImGui::SameLine();
    draw_stat_card("ACTUAL CPS", actual_cps, "DOWN-to-DOWN",     160);

    ImGui::Spacing();
    draw_next_click(is_right ? "NextClickR" : "NextClickL", replay);
    ImGui::Spacing();

    ImGui::Text("Dataset CPS: %.2f", dataset.cps());
    ImGui::SameLine();
    ImGui::Text(" | Target CPS: %.2f", replay.target_cps);
    ImGui::SameLine();
    ImGui::Text(" | Actual CPS: %.2f", replay.actual_cps);

    ImGui::Spacing();
    ImGui::TextDisabled("DATASET PROGRESS");
    const float progress = total == 0
        ? 0.0f
        : static_cast<float>(replay.current_index) / static_cast<float>(total);
    ImGui::ProgressBar(progress, ImVec2(-1, 18));

    ImGui::Spacing();
    ImGui::TextDisabled("ACTUAL DOWN-to-DOWN INTERVAL HISTORY");
    const std::vector<float> intervals = stats.interval_history();
    if (intervals.empty()) {
        ImGui::TextDisabled("No data available.");
    } else {
        float max_value = 1.0f;
        for (const float v : intervals) max_value = std::max(max_value, v);
        ImGui::PlotLines(is_right ? "##interval_r" : "##interval_l",
                         intervals.data(), static_cast<int>(intervals.size()),
                         0, nullptr, 0.0f, max_value * 1.05f, ImVec2(-1, 120));
    }

    ImGui::Spacing();
    const char* btn_label = running
        ? (is_right ? "STOP RMB REPLAY"  : "STOP LMB REPLAY")
        : (is_right ? "START RMB REPLAY" : "START LMB REPLAY");

    if (recording) ImGui::BeginDisabled();

    if (ImGui::Button(btn_label, ImVec2(200, 42))) {
        if (running) {
            engine.stop();
        } else {
            const bool loaded = is_right ? app.load_dataset_right() : app.load_dataset();
            if (loaded) engine.start(app.config);
        }
    }

    if (recording) ImGui::EndDisabled();

    ImGui::SameLine();
    if (recording) {
        ImGui::TextDisabled("Stop recording before starting replay.");
    } else {
        ImGui::TextDisabled("Toggle: %s | Hold %s | Target: javaw.exe",
            app.config.toggle_hotkey_enabled ? Input::key_name(app.config.toggle_key) : "Disabled",
            is_right ? "RIGHT mouse button" : "LEFT mouse button");
    }
}
} // namespace

void draw_dashboard(AppState& app) {
    ImGui::Text("Dashboard");
    ImGui::SameLine();
    ImGui::TextDisabled("/ live replay monitor");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("DashboardTabs")) {
        if (ImGui::BeginTabItem("LMB")) {
            draw_engine_section(app, "LMB", app.replay, app.dataset, app.statistics, false);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("RMB")) {
            draw_engine_section(app, "RMB", app.replay_right, app.dataset_right, app.statistics_right, true);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

