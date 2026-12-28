#pragma once

#include "ReplayConfig.h"
#include "ReplaySnapshot.h"
#include "../data/Dataset.h"
#include "../input/Input.h"
#include "../platform/Platform.h"
#include "../stats/Statistics.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <thread>

class ReplayEngine {
public:
    ReplayEngine(Dataset& dataset,
                 Input& input,
                 Platform& platform,
                 Statistics& statistics);
    ~ReplayEngine();

    void start(const ReplayConfig& config);
    void stop();
    ReplaySnapshot snapshot() const;

    void set_dataset(Dataset& dataset) { dataset_ = &dataset; }
    void set_right_click_mode(bool right_click) { right_click_mode_ = right_click; }

private:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    struct RuntimeState {
        ReplayStatus status = ReplayStatus::stopped;
        std::size_t current_index = 0;
        long long next_click_ms = 0;
        long long current_interval_ms = 0;
        long long click_count = 0;
        double target_cps = 0.0;
        double actual_cps = 0.0;
    };

    // --- wave randomizer ---
    // Xoshiro128** PRNG — stesso algoritmo di RecoveredRandom di slinky
    struct Xoshiro {
        std::uint32_t s[4];
        void seed_from_device();
        std::uint32_t next();
        float uniform();          // [0, 1)
        float interval(float lo, float hi);
        bool  chance(float p);
        float gaussian();         // box-muller, cached
    private:
        bool  g_valid_ = false;
        float g_cache_ = 0.f;
    };

    // Smooth interpolator: moves between two random values over a fixed period.
    // Adds autocorrelation, following the same idea as RecoveredRandom::Smooth.
    struct Smoother {
        float left  = 0.f;
        float right = 0.f;
        double timestamp = -1e9;
        float sample(float lo, float hi, double period_s, double now, Xoshiro& rng);
        bool  gate  (float lo, float hi, double period_s, double now, Xoshiro& rng);
    };

    struct WaveState {
        Smoother amp;      // global amplitude: 0.2 to 0.3, period 30s
        Smoother slow;     // slow wave: -0.1 to 0.1, period 120s
        Smoother medium;   // medium wave: -0.1 to 0.1, period 30s
        Smoother fast;     // fast wave: -0.05 to 0.05, period 5s
        Smoother exhaust_gate;   // exhaust gate, period 300s
        Xoshiro  rng;
        // gaussian per wave finale e exhaust
        bool     gauss_valid = false;
        float    gauss_cache = 0.f;
        int      exhaust_countdown = 0;
        void reset() { *this = WaveState{}; }
    };

    // Returns the interval modified by the wave randomizer (ms).
    // base_interval_ms is the dataset interval already scaled by speed.
    long wave_interval(long base_interval_ms, WaveState& ws) const;

    void worker();
    bool wait_until(TimePoint deadline,
                    bool& toggle_was_down,
                    bool& inventory_was_down,
                    bool& inventory_open);
    bool toggle_inventory(bool& was_down, bool& inventory_open);
    long scaled_interval(std::size_t index) const;
    double target_cps(std::size_t index) const;
    bool is_button_held() const;

    Dataset* dataset_;
    Input& input_;
    Platform& platform_;
    Statistics& statistics_;
    bool right_click_mode_ = false;

    ReplayConfig config_{};
    RuntimeState state_{};
    WaveState    wave_{};

    std::thread thread_;
    std::atomic<bool> stop_requested_{false};
    mutable std::mutex state_mutex_;
};

