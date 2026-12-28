// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <atomic>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

// install_mouse_hook() starts a dedicated thread with asynchronous Raw Input
// (WM_INPUT) instead of the synchronous WH_MOUSE_LL hook on every system mouse event.
class Input {
public:
    Input() = default;
    ~Input();

    bool install_mouse_hook();
    void uninstall_mouse_hook();

    bool mouse_held() const;
    bool key_down(int vk) const;
    bool key_just_pressed(int vk, bool& was_down) const;

    void set_mouse_down_callback(std::function<void()> callback);
    void set_mouse_up_callback(std::function<void()> callback);

    void set_right_mouse_down_callback(std::function<void()> callback);
    void set_right_mouse_up_callback(std::function<void()> callback);

    bool right_mouse_held() const;

    static const char* key_name(int vk);

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param);
    void raw_thread(std::promise<bool>& ready);

    std::atomic<bool> left_button_down_{false};
    std::atomic<bool> right_button_down_{false};

    std::thread raw_thread_;
    std::atomic<DWORD> raw_thread_id_{0};

    mutable std::mutex callback_mutex_;
    std::function<void()> mouse_down_callback_;
    std::function<void()> mouse_up_callback_;
    std::function<void()> right_mouse_down_callback_;
    std::function<void()> right_mouse_up_callback_;
};
