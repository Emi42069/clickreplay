#include "AppState.h"
#include "HotkeyPreferences.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <iomanip>
#include <random>
#include <sstream>

AppState::AppState()
    : replay(dataset, input, platform, statistics),
      replay_right(dataset_right, input, platform, statistics_right),
      recorder(dataset, input, statistics),
      recorder_right(dataset_right, input, statistics_right) {

    replay_right.set_right_click_mode(true);
    recorder_right.set_right_click_mode(true);
    recorder.set_right_click_mode(false);

    preferences::load_hotkeys(config, recording_config);
}

void AppState::save_hotkeys() {
    hotkey_status = preferences::save_hotkeys(config, recording_config)
        ? "Hotkeys saved" : "Could not save hotkeys";
}

AppState::~AppState() {
    recorder.stop();
    recorder_right.stop();
    replay.stop();
    replay_right.stop();
}

static bool load_dataset_impl(Dataset& ds, const std::string& path,
    std::uint32_t& seed, bool random_seed, Statistics& stats) {
    std::string error;
    if (!ds.load_csv(path, error)) {
        stats.log(error);
        return false;
    }
    if (random_seed) {
        std::random_device rd;
        seed = static_cast<std::uint32_t>(rd());
    }
    ds.shuffle(seed);
    stats.reset();
    std::ostringstream msg;
    msg << "Loaded " << ds.size() << " intervals. Seed=" << seed;
    stats.log(msg.str());
    std::ostringstream cps;
    cps << std::fixed << std::setprecision(2)
        << "Theoretical dataset CPS: " << ds.cps();
    stats.log(cps.str());
    return true;
}

bool AppState::load_dataset() {
    if (recorder.snapshot().status == RecordingStatus::recording) {
        statistics.log("Stop recording before loading a dataset.");
        return false;
    }
    if (csv_path.empty()) {
        statistics.log("Select a left-click CSV file first.");
        return false;
    }
    return load_dataset_impl(dataset, csv_path, config.seed,
        config.random_seed, statistics);
}

bool AppState::load_dataset_right() {
    if (recorder_right.snapshot().status == RecordingStatus::recording) {
        statistics_right.log("Stop recording before loading a dataset.");
        return false;
    }
    if (csv_path_right.empty()) {
        statistics_right.log("Select a right-click CSV file first.");
        return false;
    }
    return load_dataset_impl(dataset_right, csv_path_right, config.seed,
        config.random_seed, statistics_right);
}

