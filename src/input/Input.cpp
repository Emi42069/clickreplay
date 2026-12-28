// Copyright (c) 2026 Emi.
//
// This file is part of Click Replay GUI.
// Licensed under the Click Replay GUI Non-Commercial Source License 1.0.
// See LICENSE in the project root for the full license text.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "Input.h"

#include <utility>

namespace {
Input* g_input = nullptr;
}

Input::~Input() {
    uninstall_mouse_hook();
}

bool Input::install_mouse_hook() {
    if (raw_thread_.joinable()) {
        return true;
    }

    g_input = this;
    std::promise<bool> ready;
    std::future<bool> ready_future = ready.get_future();
    raw_thread_ = std::thread([this, &ready]() { raw_thread(ready); });

    if (!ready_future.get()) {
        raw_thread_.join();
        g_input = nullptr;
        return false;
    }
    return true;
}

void Input::uninstall_mouse_hook() {
    if (raw_thread_.joinable()) {
        const DWORD tid = raw_thread_id_.load();
        if (tid) PostThreadMessageW(tid, WM_QUIT, 0, 0);
        raw_thread_.join();
    }
    raw_thread_id_ = 0;
    left_button_down_ = false;
    right_button_down_ = false;

    if (g_input == this) {
        g_input = nullptr;
    }
}

bool Input::mouse_held() const {
    return left_button_down_.load(std::memory_order_relaxed);
}

bool Input::right_mouse_held() const {
    return right_button_down_.load(std::memory_order_relaxed);
}

void Input::set_right_mouse_down_callback(std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    right_mouse_down_callback_ = std::move(callback);
}

void Input::set_right_mouse_up_callback(std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    right_mouse_up_callback_ = std::move(callback);
}

bool Input::key_down(int vk) const {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool Input::key_just_pressed(int vk, bool& was_down) const {
    const bool down = key_down(vk);
    const bool pressed = down && !was_down;
    was_down = down;
    return pressed;
}

void Input::set_mouse_down_callback(std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    mouse_down_callback_ = std::move(callback);
}

void Input::set_mouse_up_callback(std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    mouse_up_callback_ = std::move(callback);
}

const char* Input::key_name(int vk) {
    switch (vk) {
    case VK_F1: return "F1";
    case VK_F2: return "F2";
    case VK_F3: return "F3";
    case VK_F4: return "F4";
    case VK_F5: return "F5";
    case VK_F6: return "F6";
    case VK_F7: return "F7";
    case VK_F8: return "F8";
    case VK_F9: return "F9";
    case VK_F10: return "F10";
    case VK_F11: return "F11";
    case VK_F12: return "F12";
    case VK_SPACE: return "SPACE";
    case VK_TAB: return "TAB";
    case VK_RETURN: return "ENTER";
    case VK_ESCAPE: return "ESC";
    case VK_BACK: return "BACKSPACE";
    case VK_SHIFT: return "SHIFT";
    case VK_CONTROL: return "CTRL";
    case VK_MENU: return "ALT";
    case VK_CAPITAL: return "CAPS LOCK";
    case VK_INSERT: return "INSERT";
    case VK_DELETE: return "DELETE";
    case VK_HOME: return "HOME";
    case VK_END: return "END";
    case VK_PRIOR: return "PAGE UP";
    case VK_NEXT: return "PAGE DOWN";
    case VK_UP: return "UP";
    case VK_DOWN: return "DOWN";
    case VK_LEFT: return "LEFT";
    case VK_RIGHT: return "RIGHT";
    case VK_LBUTTON: return "MOUSE 1";
    case VK_RBUTTON: return "MOUSE 2";
    case VK_MBUTTON: return "MOUSE 3";
    default: break;
    }

    static char buffer[2];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        buffer[0] = static_cast<char>(vk);
        buffer[1] = '\0';
        return buffer;
    }

    return "UNKNOWN";
}

void Input::raw_thread(std::promise<bool>& ready) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    const HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"ClickReplayRawInput";
    RegisterClassExW(&wc); // ERROR_CLASS_ALREADY_EXISTS e' ok

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0,
                                HWND_MESSAGE, nullptr, inst, nullptr);

    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01; // generic desktop
    rid.usUsage     = 0x02; // mouse
    rid.dwFlags     = RIDEV_INPUTSINK; // anche quando javaw.exe e' in foreground
    rid.hwndTarget  = hwnd;

    if (!hwnd || !RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
        if (hwnd) DestroyWindow(hwnd);
        UnregisterClassW(wc.lpszClassName, inst);
        ready.set_value(false);
        return;
    }

    raw_thread_id_ = GetCurrentThreadId();
    ready.set_value(true);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    rid.dwFlags = RIDEV_REMOVE;
    rid.hwndTarget = nullptr;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, inst);
}

LRESULT CALLBACK Input::wnd_proc(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param) {
    if (msg == WM_INPUT && g_input) {
        alignas(8) BYTE buffer[64];
        UINT size = sizeof(buffer);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l_param), RID_INPUT,
                            buffer, &size, sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1)) {
            const auto* ri = reinterpret_cast<const RAWINPUT*>(buffer);
            if (ri->header.dwType == RIM_TYPEMOUSE && ri->header.hDevice != nullptr) {
                const USHORT f = ri->data.mouse.usButtonFlags;
                // down before up: a fast report can contain both
                if (f & RI_MOUSE_LEFT_BUTTON_DOWN) {
                    g_input->left_button_down_.store(true, std::memory_order_relaxed);
                    if (g_input->mouse_down_callback_) g_input->mouse_down_callback_();
                }
                if (f & RI_MOUSE_LEFT_BUTTON_UP) {
                    g_input->left_button_down_.store(false, std::memory_order_relaxed);
                    if (g_input->mouse_up_callback_) g_input->mouse_up_callback_();
                }
                if (f & RI_MOUSE_RIGHT_BUTTON_DOWN) {
                    g_input->right_button_down_.store(true, std::memory_order_relaxed);
                    if (g_input->right_mouse_down_callback_) g_input->right_mouse_down_callback_();
                }
                if (f & RI_MOUSE_RIGHT_BUTTON_UP) {
                    g_input->right_button_down_.store(false, std::memory_order_relaxed);
                    if (g_input->right_mouse_up_callback_) g_input->right_mouse_up_callback_();
                }
            }
        }
    }
    return DefWindowProcW(hwnd, msg, w_param, l_param); // obbligatorio per WM_INPUT (cleanup)
}
