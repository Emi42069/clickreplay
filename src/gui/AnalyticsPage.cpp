// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#include "AnalyticsPage.h"

#include "../AppState.h"
#include "imgui.h"

#include <algorithm>
#include <vector>

namespace {
void draw_graph(const char* label,
               const char* id,
               const std::vector<float>& values,
               float padding) {
    ImGui::TextDisabled("%s", label);

    if (values.empty()) {
        ImGui::TextDisabled("No data available.");
        return;
    }

    float max_value = 1.0f;
    for (const float value : values) max_value = std::max(max_value, value);

    ImGui::PlotLines(id, values.data(), static_cast<int>(values.size()),
                     0, nullptr, 0.0f, max_value * padding, ImVec2(-1, 180));
}

void draw_analytics_panel(Dataset& ds, Statistics& stats,
                           const char* cps_id, const char* interval_id) {
    const std::vector<float> intervals = stats.interval_history();
    const std::vector<float> cps       = stats.cps_history();

    ImGui::Text("Dataset CPS: %.2f", ds.cps());
    ImGui::Text("Target CPS: %.2f",  stats.target_cps());
    ImGui::Text("Actual CPS: %.2f",  stats.actual_cps());
    ImGui::Spacing();

    draw_graph("CPS",                      cps_id,      cps,       1.10f);
    ImGui::Spacing();
    draw_graph("ACTUAL INTERVAL (ms)", interval_id, intervals, 1.05f);

    double avg = 0.0;
    for (const float v : intervals) avg += v;
    if (!intervals.empty()) avg /= intervals.size();
    const double avg_cps = avg > 0.0 ? 1000.0 / avg : 0.0;

    ImGui::Text("Actual average DOWN-to-DOWN: %.2f ms", avg);
    ImGui::Text("Actual average CPS: %.2f", avg_cps);
}
}

void draw_analytics_page(AppState& app) {
    ImGui::Text("Analytics");
    ImGui::SameLine();
    ImGui::TextDisabled("/ replay statistics");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("AnalyticsTabs")) {
        if (ImGui::BeginTabItem("LMB")) {
            draw_analytics_panel(app.dataset, app.statistics,
                                 "##cps_l", "##interval_l");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("RMB")) {
            draw_analytics_panel(app.dataset_right, app.statistics_right,
                                 "##cps_r", "##interval_r");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

