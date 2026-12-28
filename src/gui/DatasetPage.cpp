// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "DatasetPage.h"

#include "../AppState.h"
#include "../replay/ReplaySnapshot.h"
#include "imgui.h"

#include <windows.h>
#include <commdlg.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace {
std::string browse_csv(const char* title) {
    std::array<char, MAX_PATH> filename{};
    OPENFILENAMEA dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile   = filename.data();
    dialog.nMaxFile    = static_cast<DWORD>(filename.size());
    dialog.lpstrFilter = "CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
    dialog.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    dialog.lpstrTitle  = title;
    if (GetOpenFileNameA(&dialog))
        return filename.data();
    return {};
}

void draw_dataset_row(AppState& app, bool is_right, bool running) {
    const char* label     = is_right ? "Right click (RMB)" : "Left click  (LMB)";
    const char* id_path   = is_right ? "##rpath"   : "##lpath";
    const char* id_browse = is_right ? "Browse##r" : "Browse##l";
    const char* id_load   = is_right ? "Load##r"   : "Load##l";
    std::string& path_ref = is_right ? app.csv_path_right : app.csv_path;
    Dataset&     ds       = is_right ? app.dataset_right   : app.dataset;

    ImGui::TextUnformatted(label);

    std::array<char, 2048> buf{};
    std::strncpy(buf.data(), path_ref.c_str(), buf.size() - 1);
    ImGui::SetNextItemWidth(-240);
    if (!running && ImGui::InputText(id_path, buf.data(), buf.size()))
        path_ref = buf.data();
    ImGui::SameLine();
    if (!running && ImGui::Button(id_browse, ImVec2(90, 0))) {
        auto p = browse_csv(is_right ? "Select right-click CSV" : "Select left-click CSV");
        if (!p.empty()) {
            path_ref = p;
            if (is_right) app.load_dataset_right();
            else          app.load_dataset();
        }
    }
    ImGui::SameLine();
    if (!running && ImGui::Button(id_load, ImVec2(90, 0))) {
        if (is_right) app.load_dataset_right();
        else          app.load_dataset();
    }
    if (!ds.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%zu intervals  %.2f CPS", ds.size(), ds.cps());
    }
}

void draw_dataset_preview(const char* label, Dataset& ds) {
    if (ds.empty()) {
        ImGui::TextDisabled("No dataset loaded.");
        return;
    }

    ImGui::Text("Loaded intervals: %zu", ds.size());
    ImGui::Text("Dataset CPS: %.2f", ds.cps());
    ImGui::Spacing();

    const std::vector<long> intervals = ds.values();
    const std::size_t row_count = std::min<std::size_t>(intervals.size(), 500);

    ImGui::BeginChild(label, ImVec2(0, 0), true);
    if (ImGui::BeginTable("Intervals", 4,
                          ImGuiTableFlags_Borders |
                          ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_ScrollY |
                          ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("#");
        ImGui::TableSetupColumn("Interval");
        ImGui::TableSetupColumn("Seconds");
        ImGui::TableSetupColumn("Approx. CPS");
        ImGui::TableHeadersRow();

        for (std::size_t i = 0; i < row_count; ++i) {
            const float interval = static_cast<float>(intervals[i]);
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::Text("%zu", i + 1);
            ImGui::TableNextColumn(); ImGui::Text("%.0f ms", interval);
            ImGui::TableNextColumn(); ImGui::Text("%.3f s", interval / 1000.0f);
            ImGui::TableNextColumn(); ImGui::Text("%.2f", 1000.0f / interval);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}
} // namespace

void draw_dataset_page(AppState& app) {
    const bool lmb_running = app.replay.snapshot().status != ReplayStatus::stopped;
    const bool rmb_running = app.replay_right.snapshot().status != ReplayStatus::stopped;
    const bool recording   = app.recorder.snapshot().status == RecordingStatus::recording
                          || app.recorder_right.snapshot().status == RecordingStatus::recording;
    const bool running = lmb_running || rmb_running || recording;

    ImGui::Text("Dataset");
    ImGui::SameLine();
    ImGui::TextDisabled("/ preview");
    ImGui::Separator();
    ImGui::Spacing();

    draw_dataset_row(app, false, running);
    ImGui::Spacing();
    draw_dataset_row(app, true,  running);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("DatasetPreviewTabs")) {
        if (ImGui::BeginTabItem("LMB Dataset")) {
            draw_dataset_preview("LMBPreview", app.dataset);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("RMB Dataset")) {
            draw_dataset_preview("RMBPreview", app.dataset_right);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

