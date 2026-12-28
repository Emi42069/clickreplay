#include "ReplayEngine.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>
#include <sstream>
#include <string>
#include <thread>

// ---------------------------------------------------------------------------
// Xoshiro128** PRNG
// ---------------------------------------------------------------------------
static inline std::uint32_t rotl32(std::uint32_t x, int k) {
    return (x << k) | (x >> (32 - k));
}

void ReplayEngine::Xoshiro::seed_from_device() {
    std::random_device rd;
    do {
        s[0] = rd(); s[1] = rd(); s[2] = rd(); s[3] = rd();
    } while (!(s[0] | s[1] | s[2] | s[3]));
    g_valid_ = false;
}

std::uint32_t ReplayEngine::Xoshiro::next() {
    const std::uint32_t result = rotl32(s[1] * 5, 7) * 9;
    const std::uint32_t t = s[1] << 9;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl32(s[3], 11);
    return result;
}

float ReplayEngine::Xoshiro::uniform() {
    return (next() >> 8) * (1.f / (1 << 24));
}

float ReplayEngine::Xoshiro::interval(float lo, float hi) {
    return lo + uniform() * (hi - lo);
}

bool ReplayEngine::Xoshiro::chance(float p) {
    return uniform() < p;
}

float ReplayEngine::Xoshiro::gaussian() {
    // Box-Muller: produces two samples and caches one
    if (g_valid_) { g_valid_ = false; return g_cache_; }
    float x, y, r;
    do {
        x = uniform() * 2.f - 1.f;
        y = uniform() * 2.f - 1.f;
        r = x*x + y*y;
    } while (r >= 1.f || r == 0.f);
    float f = std::sqrt(-2.f * std::log(r) / r);
    g_cache_ = y * f; g_valid_ = true;
    return x * f;
}

// ---------------------------------------------------------------------------
// Smoother
// ---------------------------------------------------------------------------
float ReplayEngine::Smoother::sample(float lo, float hi,
                                     double period_s, double now,
                                     ReplayEngine::Xoshiro& rng) {
    if (timestamp < 0.0 || now >= timestamp + period_s) {
        timestamp = now;
        if (left == 0.f && right == 0.f) {
            do { left = rng.uniform(); right = rng.uniform(); }
            while (std::fabs(left - right) < 0.2f);
        } else {
            left = right;
            do { right = rng.uniform(); }
            while (std::fabs(left - right) < 0.2f);
        }
    }
    double phase = (now - timestamp) / period_s;
    if (phase < 0.0) phase = 0.0;
    if (phase > 1.0) phase = 1.0;
    float curve = left + (right - left) * static_cast<float>(phase);
    return lo + curve * (hi - lo);
}

bool ReplayEngine::Smoother::gate(float lo, float hi,
                                  double period_s, double now,
                                  ReplayEngine::Xoshiro& rng) {
    float threshold = rng.uniform();
    return sample(lo, hi, period_s, now, rng) > threshold;
}

// ---------------------------------------------------------------------------
// wave_interval follows AutoClickerModule.State.advance().
// base_interval_ms is already scaled by config_.speed and jitter_ms
// ---------------------------------------------------------------------------
long ReplayEngine::wave_interval(long base_interval_ms, WaveState& ws) const {
    // Convert to seconds for the rate calculation, then back to milliseconds.
    if (base_interval_ms <= 0) return base_interval_ms;

    double now = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();

    float cps = config_.wave_cps_base;

    // Three overlapping waves multiply the rate.
    float amp    = ws.amp   .sample(0.2f,  0.3f,  30.0,  now, ws.rng);
    float a      = ws.slow  .sample(-0.1f, 0.1f,  120.0, now, ws.rng);
    float b      = ws.medium.sample(-0.1f, 0.1f,  30.0,  now, ws.rng);
    float c      = ws.fast  .sample(-0.05f,0.05f, 5.0,   now, ws.rng);
    float gauss  = ws.rng.gaussian() * amp + 1.0f;

    float rate   = cps * (a + 1.0f + b + c) * gauss;
    if (rate < 0.5f) rate = 0.5f;

    float interval_s = 0.5f / rate;  // DOWN+UP pair -> period = 1/cps, half per each
    long  wave_ms    = std::max<long>(1, static_cast<long>(std::lroundf(interval_s * 1000.f)));

    // Exhaust: every ~300s, a 3% chance adds 20-30ms to the first hit.
    if (config_.exhaust_enabled) {
        if (ws.exhaust_countdown > 0) {
            --ws.exhaust_countdown;
            float penalty = ws.rng.gaussian() * 10.f + 20.f;
            if (penalty < 0.f) penalty = 0.f;
            wave_ms += static_cast<long>(penalty);
        } else if (ws.exhaust_gate.gate(0.0f, 1.0f, 300.0, now, ws.rng)) {
            if (ws.rng.chance(0.03f)) {
                ws.exhaust_countdown = ws.rng.chance(0.12f) ? 2 : 0;
                float penalty = ws.rng.gaussian() * 10.f + 20.f;
                if (penalty < 0.f) penalty = 0.f;
                wave_ms += static_cast<long>(penalty);
            }
        }
    }

    return wave_ms;
}

namespace {
    constexpr float k_minimum_speed = 0.001f;
    constexpr std::size_t k_cps_window = 100;
    constexpr auto k_inventory_poll_delay = std::chrono::milliseconds(5);
    constexpr auto k_idle_poll_delay = std::chrono::milliseconds(2);
    constexpr auto k_cps_update_interval = std::chrono::milliseconds(250);
}

ReplayEngine::ReplayEngine(Dataset& dataset,
    Input& input,
    Platform& platform,
    Statistics& statistics)
    : dataset_(&dataset),
      input_(input),
      platform_(platform),
      statistics_(statistics) {
}

ReplayEngine::~ReplayEngine() {
    stop();
}

void ReplayEngine::start(const ReplayConfig& config) {
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (state_.status != ReplayStatus::stopped) {
            return;
        }
    }

    if (thread_.joinable()) {
        thread_.join();
    }

    if (dataset_->empty()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        config_ = config;
        config_.right_click = right_click_mode_;
        state_ = RuntimeState{};
        state_.status = ReplayStatus::disarmed;
        wave_ = WaveState{};
        if (config_.wave_enabled)
            wave_.rng.seed_from_device();
    }

    stop_requested_ = false;
    thread_ = std::thread(&ReplayEngine::worker, this);
}

void ReplayEngine::stop() {
    stop_requested_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
}

ReplaySnapshot ReplayEngine::snapshot() const {
    ReplaySnapshot snapshot;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        snapshot.status = state_.status;
        snapshot.current_index = state_.current_index;
        snapshot.next_click_ms = state_.next_click_ms;
        snapshot.current_interval_ms = state_.current_interval_ms;
        snapshot.click_count = state_.click_count;
        snapshot.target_cps = state_.target_cps;
        snapshot.actual_cps = state_.actual_cps;
        snapshot.speed = config_.speed;
    }
    snapshot.dataset_size = dataset_->size();
    return snapshot;
}

bool ReplayEngine::is_button_held() const {
    return right_click_mode_ ? input_.right_mouse_held() : input_.mouse_held();
}

long ReplayEngine::scaled_interval(std::size_t index) const {
    const long interval = dataset_->interval(index);
    const float speed = std::max(config_.speed, k_minimum_speed);
    long scaled = std::max<long>(1, static_cast<long>(std::llround(interval / speed)));

    if (config_.wave_enabled) {
        // wave_interval is const but modifies wave_. The cast is safe because wave_
        // was initialized in the worker thread and scaled_interval is only called there.
        scaled = const_cast<ReplayEngine*>(this)->wave_interval(scaled,
                     const_cast<ReplayEngine*>(this)->wave_);
    } else if (config_.jitter_ms > 0.0f) {
        thread_local std::mt19937 rng{ static_cast<unsigned>(
            std::chrono::steady_clock::now().time_since_epoch().count()) };
        std::uniform_real_distribution<float> dist(-config_.jitter_ms, config_.jitter_ms);
        const long jitter = static_cast<long>(std::llround(dist(rng)));
        scaled = std::max<long>(1, scaled + jitter);
    }
    return scaled;
}

double ReplayEngine::target_cps(std::size_t index) const {
    const std::size_t total = dataset_->size();
    if (total == 0) return 0.0;
    const std::size_t count = std::min(k_cps_window, total);
    const float speed = std::max(config_.speed, k_minimum_speed);
    double total_interval = 0.0;
    for (std::size_t offset = 0; offset < count; ++offset) {
        total_interval += dataset_->interval((index + offset) % total) / speed;
    }
    if (total_interval <= 0.0) return 0.0;
    return 1000.0 * static_cast<double>(count) / total_interval;
}

bool ReplayEngine::toggle_inventory(bool& was_down, bool& inventory_open) {
    if (!config_.inventory_hotkey_enabled) {
        was_down = false;
        inventory_open = false;
        return false;
    }
    const bool down = input_.key_down(config_.inventory_key);
    if (down && !was_down) {
        inventory_open = !inventory_open;
    }
    was_down = down;
    return inventory_open;
}

bool ReplayEngine::wait_until(TimePoint deadline,
    bool& toggle_was_down,
    bool& inventory_was_down,
    bool& inventory_open) {
    while (!stop_requested_) {
        if (config_.toggle_hotkey_enabled &&
            input_.key_just_pressed(config_.toggle_key, toggle_was_down)) {
            bool armed;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                const bool was_armed = state_.status != ReplayStatus::disarmed &&
                    state_.status != ReplayStatus::stopped;
                armed = !was_armed;
                state_.status = armed ? ReplayStatus::paused : ReplayStatus::disarmed;
                state_.next_click_ms = 0;
            }
            statistics_.log(armed
                ? (right_click_mode_
                    ? "Replay armed. Hold the RIGHT mouse button over javaw.exe."
                    : "Replay armed. Hold the left mouse button over javaw.exe.")
                : "Replay paused. Press " + std::string(Input::key_name(config_.toggle_key)) + " to resume.");
            return false;
        }

        if (toggle_inventory(inventory_was_down, inventory_open)) {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.status = ReplayStatus::inventory_paused;
            state_.next_click_ms = 0;
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            if (state_.status == ReplayStatus::disarmed) {
                state_.next_click_ms = 0;
                return false;
            }
        }

        if (!is_button_held() || !platform_.is_javaw_foreground()) {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.status = ReplayStatus::paused;
            state_.next_click_ms = 0;
            return false;
        }

        const TimePoint now = Clock::now();
        if (now >= deadline) {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.next_click_ms = 0;
            return true;
        }

        const auto remaining = deadline - now;
        const auto remaining_ms = std::chrono::duration<double, std::milli>(remaining).count();
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.next_click_ms = std::max<long long>(
                0, static_cast<long long>(std::ceil(remaining_ms)));
        }

        if (remaining > std::chrono::milliseconds(3)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } else {
            std::this_thread::yield();
        }
    }
    return false;
}

void ReplayEngine::worker() {
    bool toggle_was_down = false;
    bool inventory_was_down = false;
    bool inventory_open = false;
    bool have_deadline = false;
    bool auto_arm_pending = config_.auto_arm;
    TimePoint next_deadline = Clock::now();
    TimePoint last_cps_update = Clock::now();
    long long last_click_ms = 0;
    std::size_t current_index = 0;

    statistics_.log("Replay ready.");
    statistics_.log(std::string("Replay toggle: ") + Input::key_name(config_.toggle_key));
    if (config_.auto_arm)
        statistics_.log("Auto-arm enabled: replay starts when Minecraft is detected.");
    statistics_.log(right_click_mode_
        ? "Hold the RIGHT mouse button."
        : "Hold the left mouse button.");
    statistics_.log("Clicks are sent only to a foreground javaw.exe window.");
    statistics_.log("Scheduler: absolute deadlines, DOWN-to-DOWN intervals.");

    while (!stop_requested_) {
        const std::size_t total = dataset_->size();
        if (total == 0) break;

        if (current_index >= total) {
            std::random_device rd;
            std::uint32_t seed = static_cast<std::uint32_t>(rd());
            if (seed == dataset_->seed()) ++seed;
            dataset_->shuffle(seed);
            current_index = 0;
            last_click_ms = 0;
            have_deadline = false;

            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                state_.current_index = 0;
            }

            std::ostringstream message;
            message << "Replay completed. Starting a new loop (seed " << seed << ").";
            statistics_.log(message.str());
        }

        if (config_.toggle_hotkey_enabled &&
            input_.key_just_pressed(config_.toggle_key, toggle_was_down)) {
            bool armed;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                const bool was_armed = state_.status != ReplayStatus::disarmed;
                armed = !was_armed;
                state_.status = armed ? ReplayStatus::paused : ReplayStatus::disarmed;
                state_.next_click_ms = 0;
            }
            have_deadline = false;
            auto_arm_pending = false; // an explicit toggle off is a manual pause
            statistics_.log(armed
                ? (right_click_mode_
                    ? "Replay armed. Hold the RIGHT mouse button over javaw.exe."
                    : "Replay armed. Hold the left mouse button over javaw.exe.")
                : "Replay paused. Press " + std::string(Input::key_name(config_.toggle_key)) + " to resume.");
            continue;
        }

        if (toggle_inventory(inventory_was_down, inventory_open)) {
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                state_.status = ReplayStatus::inventory_paused;
                state_.next_click_ms = 0;
            }
            have_deadline = false;
            std::this_thread::sleep_for(k_inventory_poll_delay);
            continue;
        }

        bool armed = false;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            armed = state_.status != ReplayStatus::disarmed &&
                    state_.status != ReplayStatus::stopped;
        }

        if (!armed && config_.auto_arm && auto_arm_pending &&
            platform_.is_javaw_foreground()) {
            auto_arm_pending = false;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                if (state_.status == ReplayStatus::disarmed) state_.status = ReplayStatus::paused;
                state_.next_click_ms = 0;
            }
            armed = true;
            statistics_.log(right_click_mode_
                ? "Minecraft detected. Replay armed. Hold the RIGHT mouse button over javaw.exe."
                : "Minecraft detected. Replay armed. Hold the left mouse button over javaw.exe.");
        }

        const bool can_run = armed && is_button_held() && platform_.is_javaw_foreground();
        if (!can_run) {
            bool was_active = false;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                was_active = state_.status == ReplayStatus::active;
                if (state_.status != ReplayStatus::disarmed &&
                    state_.status != ReplayStatus::inventory_paused) {
                    state_.status = ReplayStatus::paused;
                }
                state_.next_click_ms = 0;
            }
            if (was_active) {
                statistics_.log("Replay paused: mouse released or javaw.exe is not foreground.");
            }
            have_deadline = false;
            std::this_thread::sleep_for(k_idle_poll_delay);
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.status = ReplayStatus::active;
        }

        if (!have_deadline) {
            const long interval = scaled_interval(current_index);
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                state_.current_interval_ms = interval;
                state_.next_click_ms = interval;
            }
            next_deadline = Clock::now() + std::chrono::milliseconds(interval);
            have_deadline = true;
        }

        if (!wait_until(next_deadline, toggle_was_down, inventory_was_down, inventory_open)) {
            have_deadline = false;
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            if (state_.status != ReplayStatus::active) {
                state_.next_click_ms = 0;
                have_deadline = false;
                continue;
            }
        }

        if (!is_button_held() || !platform_.is_javaw_foreground()) {
            have_deadline = false;
            continue;
        }

        const long interval = scaled_interval(current_index);
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.current_interval_ms = interval;
            state_.next_click_ms = 0;
        }

        long long click_time_ms;
        if (config_.dry_run) {
            click_time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                Clock::now().time_since_epoch()).count();
        } else {
            const long hold = dataset_->hold_ms(current_index);
            std::string error;
            click_time_ms = config_.right_click
                ? platform_.send_right_click(error, hold)
                : platform_.send_left_click(error, hold);
            if (!error.empty()) statistics_.log(error);
        }

        if (last_click_ms > 0 && click_time_ms > last_click_ms) {
            statistics_.push_interval(static_cast<float>(click_time_ms - last_click_ms));
        }
        last_click_ms = click_time_ms;

        ++current_index;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.current_index = current_index;
            ++state_.click_count;
        }

        if (current_index < total) {
            next_deadline += std::chrono::milliseconds(scaled_interval(current_index));
            std::lock_guard<std::mutex> lock(state_mutex_);
            state_.current_interval_ms = scaled_interval(current_index);
        } else {
            have_deadline = false;
        }

        const TimePoint now = Clock::now();
        if (now - last_cps_update >= k_cps_update_interval) {
            const double actual = statistics_.recent_cps();
            const double target_val = target_cps(current_index);
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                state_.actual_cps = actual;
                state_.target_cps = target_val;
            }
            statistics_.set_actual_cps(actual);
            statistics_.set_target_cps(target_val);
            statistics_.push_cps(static_cast<float>(actual));
            last_cps_update = now;
        }
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        state_.status = ReplayStatus::stopped;
        state_.next_click_ms = 0;
    }
    if (stop_requested_) statistics_.log("Replay stopped.");
}

