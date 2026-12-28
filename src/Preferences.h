#pragma once

#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace preferences {
inline std::filesystem::path directory() {
    PWSTR local = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
        const auto dir = std::filesystem::path(local) / L"ClickReplayGUI";
        CoTaskMemFree(local);
        return dir;
    }
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return std::filesystem::path(exe).parent_path() / L"ClickReplayGUI";
}

inline constexpr wchar_t registry_key[] = L"Software\\Tasto";
inline bool write(const wchar_t* name, const nlohmann::json& data) {
    const auto text = data.dump();
    if (text.size() > MAXDWORD) return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, registry_key, name, REG_BINARY,
                           text.data(), static_cast<DWORD>(text.size())) == ERROR_SUCCESS;
}

inline nlohmann::json read(const wchar_t* name, const std::filesystem::path& legacy = {}) {
    DWORD bytes = 0;
    const wchar_t* key = registry_key;
    auto status = RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_BINARY,
                               nullptr, nullptr, &bytes);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        key = L"Software\\rrr";
        status = RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_BINARY, nullptr, nullptr, &bytes);
    }
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        key = L"Software\\PortDesk";
        status = RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_BINARY, nullptr, nullptr, &bytes);
    }
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        key = L"Software\\ClickReplayGUI";
        status = RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_BINARY, nullptr, nullptr, &bytes);
    }
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        if (legacy.empty()) return {};
        std::ifstream in(legacy);
        if (!in) return {};
        auto data = nlohmann::json::parse(in, nullptr, false);
        if (data.is_object()) write(name, data);
        return data;
    }
    if (status != ERROR_SUCCESS || !bytes) return {};
    std::string text(bytes, '\0');
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_BINARY,
                     nullptr, text.data(), &bytes) != ERROR_SUCCESS) return {};
    auto data = nlohmann::json::parse(text.begin(), text.begin()+bytes, nullptr, false);
    if (key != registry_key && !data.is_discarded()) write(name, data);
    return data;
}
}
