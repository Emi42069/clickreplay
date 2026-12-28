// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#include "Dataset.h"

#include <algorithm>
#include <exception>
#include <fstream>
#include <random>
#include <sstream>
#include <utility>

bool Dataset::load_csv(const std::string& path, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "Failed to open file: " + path;
        return false;
    }

    std::vector<long> intervals;
    std::vector<long> holds;
    std::string line;
    bool first_line = true;

    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }

        if (first_line) {
            first_line = false;
            const bool has_letters =
                line.find_first_of("abcdefghijklmnopqrstuvwxyz"
                                   "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::string::npos;
            if (has_letters) {
                continue;
            }
        }

        std::stringstream row(line);
        std::string field;
        std::vector<std::string> fields;

        while (std::getline(row, field, ',')) {
            fields.push_back(field);
        }

        if (fields.size() < 3) {
            continue;
        }

        try {
            const long value = std::stol(fields[2]);
            if (value <= 0) {
                continue;
            }

            // Column 4 (hold_ms) is optional for backward compatibility with
            // 3-column datasets recorded before hold-duration capture existed.
            long hold = 10;
            if (fields.size() >= 4) {
                try {
                    const long hold_value = std::stol(fields[3]);
                    if (hold_value > 0) {
                        hold = hold_value;
                    }
                } catch (const std::exception&) {
                    // Keep default hold for malformed column 4.
                }
            }

            intervals.push_back(value);
            holds.push_back(hold);
        } catch (const std::exception&) {
            // Ignore malformed rows, as the original loader did.
        }
    }

    if (intervals.empty()) {
        error = "No valid interval found in CSV column 3.";
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        intervals_ = std::move(intervals);
        hold_ms_ = std::move(holds);
        seed_ = 0;
    }

    error.clear();
    return true;
}

bool Dataset::save_csv(const std::string& path, std::string& error) const {
    const std::vector<long> intervals = values();
    if (intervals.empty()) {
        error = "The dataset is empty.";
        return false;
    }

    std::ofstream file(path);
    if (!file) {
        error = "Failed to create file: " + path;
        return false;
    }

    const std::vector<long> holds = [this] {
        std::lock_guard<std::mutex> lock(mutex_);
        return hold_ms_;
    }();

    file << "index,timestamp_ms,interval_ms,hold_ms\n";

    long long timestamp = 0;
    for (std::size_t i = 0; i < intervals.size(); ++i) {
        if (i > 0) {
            timestamp += intervals[i - 1];
        }

        const long hold = i < holds.size() ? holds[i] : 10;
        file << i << ',' << timestamp << ',' << intervals[i] << ',' << hold << '\n';
    }

    if (!file) {
        error = "Failed while writing file: " + path;
        return false;
    }

    error.clear();
    return true;
}

void Dataset::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    intervals_.clear();
    hold_ms_.clear();
    seed_ = 0;
}

void Dataset::append_interval(long interval, long hold_ms) {
    if (interval <= 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    intervals_.push_back(interval);
    hold_ms_.push_back(hold_ms > 0 ? hold_ms : 10);
}

bool Dataset::empty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return intervals_.empty();
}

std::size_t Dataset::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return intervals_.size();
}

long Dataset::interval(std::size_t index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return intervals_.at(index);
}

void Dataset::set_last_hold_ms(long hold_ms) {
    if (hold_ms <= 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (!hold_ms_.empty()) {
        hold_ms_.back() = hold_ms;
    }
}

long Dataset::hold_ms(std::size_t index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return index < hold_ms_.size() ? hold_ms_[index] : 10;
}

std::vector<long> Dataset::values() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return intervals_;
}

void Dataset::shuffle(std::uint32_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::size_t> order(intervals_.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }

    std::mt19937 generator(seed);
    std::shuffle(order.begin(), order.end(), generator);

    std::vector<long> new_intervals(intervals_.size());
    std::vector<long> new_holds(intervals_.size(), 10);
    for (std::size_t i = 0; i < order.size(); ++i) {
        new_intervals[i] = intervals_[order[i]];
        if (order[i] < hold_ms_.size()) {
            new_holds[i] = hold_ms_[order[i]];
        }
    }

    intervals_ = std::move(new_intervals);
    hold_ms_ = std::move(new_holds);
    seed_ = seed;
}

std::uint32_t Dataset::seed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return seed_;
}

double Dataset::cps() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (intervals_.size() < 2) {
        return 0.0;
    }

    double total = 0.0;
    for (std::size_t i = 1; i < intervals_.size(); ++i) {
        total += intervals_[i];
    }

    return total > 0.0
        ? 1000.0 * static_cast<double>(intervals_.size() - 1) / total
        : 0.0;
}

