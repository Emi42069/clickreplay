#pragma once

#include "data/Dataset.h"
#include "input/Input.h"
#include "platform/Platform.h"
#include "replay/ReplayConfig.h"
#include "replay/ReplayEngine.h"
#include "recording/Recorder.h"
#include "recording/RecordingConfig.h"
#include "stats/Statistics.h"

#include <string>

enum class Page {
    Dashboard,
    Dataset,
    Recorder,
    Analytics,
    Settings,
    Logs
};

class AppState {
public:
    AppState();
    ~AppState();

    Dataset dataset;
    Dataset dataset_right;
    Statistics statistics;
    Statistics statistics_right;
    Input input;
    Platform platform;
    ReplayConfig config;
    RecordingConfig recording_config;
    ReplayEngine replay;
    ReplayEngine replay_right;
    Recorder recorder;
    Recorder recorder_right;

    std::string csv_path;
    std::string csv_path_right;

    void save_hotkeys();
    std::string hotkey_status;
    bool load_dataset();
    bool load_dataset_right();

    Page page = Page::Dashboard;
};

