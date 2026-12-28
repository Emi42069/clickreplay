#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "Platform.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cwchar>
#include <sstream>
#include <thread>

namespace {
constexpr long k_min_hold_ms = 1;
constexpr long k_max_hold_ms = 250;

// Cache is_javaw_foreground() per process to avoid calling OpenProcess every ms.
// Invalidate the cache when the foreground window HWND changes.
struct ForegroundCache {
    HWND      hwnd     = nullptr;
    bool      is_javaw = false;
};
thread_local ForegroundCache g_fg_cache;
}

bool Platform::is_javaw_foreground() const {
    const HWND window = GetForegroundWindow();
    if (!window) {
        g_fg_cache = {};
        return false;
    }

    // cache hit: same window, same result
    if (window == g_fg_cache.hwnd) {
        return g_fg_cache.is_javaw;
    }

    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    if (!process_id) {
        g_fg_cache = { window, false };
        return false;
    }

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (!process) {
        g_fg_cache = { window, false };
        return false;
    }

    wchar_t path[MAX_PATH] = {};
    DWORD path_size = ARRAYSIZE(path);
    bool is_javaw = false;

    if (QueryFullProcessImageNameW(process, 0, path, &path_size)) {
        const wchar_t* name = std::wcsrchr(path, L'\\');
        name = name ? name + 1 : path;
        is_javaw = _wcsicmp(name, L"javaw.exe") == 0;
    }

    CloseHandle(process);
    g_fg_cache = { window, is_javaw };
    return is_javaw;
}

long long Platform::send_right_click(std::string& error, long hold_ms) const {
    const long clamped_hold = std::clamp(hold_ms, k_min_hold_ms, k_max_hold_ms);

    INPUT down{};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;

    INPUT up{};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_RIGHTUP;

    const auto start = std::chrono::steady_clock::now();
    const UINT down_sent = SendInput(1, &down, sizeof(down));

    std::this_thread::sleep_for(std::chrono::milliseconds(clamped_hold));

    const UINT up_sent = SendInput(1, &up, sizeof(up));

    if (down_sent != 1 || up_sent != 1) {
        std::ostringstream message;
        message << "SendInput failed: down=" << down_sent
                << " up=" << up_sent
                << " GetLastError=" << GetLastError();
        error = message.str();
    } else {
        error.clear();
    }

    return std::chrono::duration_cast<std::chrono::milliseconds>(
        start.time_since_epoch()).count();
}

long long Platform::send_left_click(std::string& error, long hold_ms) const {
    const long clamped_hold = std::clamp(hold_ms, k_min_hold_ms, k_max_hold_ms);

    INPUT down{};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;

    INPUT up{};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_LEFTUP;

    const auto start = std::chrono::steady_clock::now();
    const UINT down_sent = SendInput(1, &down, sizeof(down));

    std::this_thread::sleep_for(std::chrono::milliseconds(clamped_hold));

    const UINT up_sent = SendInput(1, &up, sizeof(up));

    if (down_sent != 1 || up_sent != 1) {
        std::ostringstream message;
        message << "SendInput failed: down=" << down_sent
                << " up=" << up_sent
                << " GetLastError=" << GetLastError();
        error = message.str();
    } else {
        error.clear();
    }

    return std::chrono::duration_cast<std::chrono::milliseconds>(
        start.time_since_epoch()).count();
}

