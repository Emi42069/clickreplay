// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#include "LogsPage.h"

#include "../AppState.h"
#include "imgui.h"

#include <string>
#include <vector>

namespace {
void draw_log_panel(Statistics& stats) {
    if (ImGui::Button("Clear Logs")) stats.clear_logs();
    ImGui::Spacing();
    ImGui::BeginChild("LogView", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
    const std::vector<std::string> logs = stats.logs();
    for (const std::string& line : logs) ImGui::TextUnformatted(line.c_str());
    ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}
}

void draw_logs_page(AppState& app) {
    ImGui::Text("Logs");
    ImGui::SameLine();
    ImGui::TextDisabled("/ replay events");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::BeginTabBar("LogsTabs")) {
        if (ImGui::BeginTabItem("LMB")) {
            draw_log_panel(app.statistics);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("RMB")) {
            draw_log_panel(app.statistics_right);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

