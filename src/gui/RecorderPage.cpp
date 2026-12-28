// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "RecorderPage.h"

#include "../AppState.h"
#include "../input/Input.h"
#include "../recording/RecordingSnapshot.h"
#include "imgui.h"

#include <array>
#include <commdlg.h>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
void choose_save_path(AppState& app, bool is_right) {
    std::array<char, MAX_PATH> filename{};
    std::strncpy(filename.data(),
        is_right ? "recording_right.csv" : "recording.csv",
        filename.size() - 1);

    OPENFILENAMEA dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = filename.data();
    dialog.nMaxFile = static_cast<DWORD>(filename.size());
    dialog.lpstrFilter = "CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
    dialog.lpstrDefExt = "csv";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    dialog.lpstrTitle = is_right ? "Save right-click dataset" : "Save recorded dataset";

    if (!GetSaveFileNameA(&dialog)) return;

    Dataset&     ds       = is_right ? app.dataset_right : app.dataset;
    std::string& path_ref = is_right ? app.csv_path_right : app.csv_path;
    Statistics&  stats    = is_right ? app.statistics_right : app.statistics;
    std::string error;
    if (ds.save_csv(filename.data(), error)) {
        path_ref = filename.data();
        stats.log("Recorded dataset saved to " + path_ref);
    } else {
        stats.log(error);
    }
}

const char* status_text(RecordingStatus status) {
    return status == RecordingStatus::recording ? "RECORDING" : "IDLE";
}

void draw_stat(const char* label, const char* value, float width) {
    ImGui::BeginChild(label, ImVec2(width, 92), true);
    ImGui::TextDisabled("%s", label);
    ImGui::Spacing();
    ImGui::Text("%s", value);
    ImGui::EndChild();
}

void draw_recorder_panel(AppState& app, bool is_right) {
    Recorder&    rec         = is_right ? app.recorder_right : app.recorder;
    ReplayEngine& engine     = is_right ? app.replay_right   : app.replay;
    const char*  interval_label = is_right
        ? "Intervals measure physical RIGHTDOWN-to-RIGHTDOWN time."
        : "Intervals measure physical LEFTDOWN-to-LEFTDOWN time.";
    const char*  how_to_click = is_right
        ? "Start recording, then right-click normally. The low-level mouse hook ignores injected clicks."
        : "Start recording, then click normally. The low-level mouse hook ignores injected clicks.";

    const RecordingSnapshot recording = rec.snapshot();
    const bool is_recording   = recording.status == RecordingStatus::recording;
    const bool replay_running = engine.snapshot().status != ReplayStatus::stopped;

    char clicks[64], duration[64], cps[64], last_interval[64];
    std::snprintf(clicks,        sizeof(clicks),        "%zu",       recording.click_count);
    std::snprintf(duration,      sizeof(duration),      "%.2f s",    recording.duration_ms / 1000.0);
    std::snprintf(cps,           sizeof(cps),           "%.2f",      recording.cps);
    std::snprintf(last_interval, sizeof(last_interval), "%lld ms",   recording.last_interval_ms);

    draw_stat("STATUS",   status_text(recording.status), 180); ImGui::SameLine();
    draw_stat("CLICKS",   clicks,   180); ImGui::SameLine();
    draw_stat("DURATION", duration, 180); ImGui::SameLine();
    draw_stat("CPS",      cps,      180);

    ImGui::Spacing();
    ImGui::Text("Intervals recorded: %zu", recording.interval_count);
    ImGui::Text("Last interval: %s", recording.interval_count > 0 ? last_interval : "--");
    ImGui::TextDisabled("%s", interval_label);

    ImGui::Spacing();
    if (is_recording) {
        if (ImGui::Button(is_right ? "STOP RECORDING##r" : "STOP RECORDING##l", ImVec2(190, 42)))
            rec.stop();
    } else {
        if (replay_running) ImGui::BeginDisabled();
        if (ImGui::Button(is_right ? "START RECORDING##r" : "START RECORDING##l", ImVec2(190, 42)))
            rec.start();
        if (replay_running) ImGui::EndDisabled();
    }

    ImGui::SameLine();
    if (recording.interval_count == 0 || is_recording) ImGui::BeginDisabled();
    if (ImGui::Button(is_right ? "SAVE DATASET##r" : "SAVE DATASET##l", ImVec2(150, 42)))
        choose_save_path(app, is_right);
    if (recording.interval_count == 0 || is_recording) ImGui::EndDisabled();

    if (!is_recording && replay_running) {
        ImGui::Spacing();
        ImGui::TextDisabled("Stop the replay before starting a new recording.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Text("How it works");
    ImGui::TextDisabled("%s", how_to_click);
    ImGui::TextDisabled("The first click starts the timing sequence; each following click adds one interval.");
    ImGui::TextDisabled("Toggle recording: %s",
        app.recording_config.toggle_hotkey_enabled
            ? Input::key_name(app.recording_config.toggle_key)
            : "Disabled");
}
} // namespace

void draw_recorder_page(AppState& app) {
    ImGui::Text("Recorder");
    ImGui::SameLine();
    ImGui::TextDisabled("/ build click timing datasets");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("RecorderTabs")) {
        if (ImGui::BeginTabItem("Left click (LMB)")) {
            draw_recorder_panel(app, false);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Right click (RMB)")) {
            draw_recorder_panel(app, true);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

