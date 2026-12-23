// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <windows.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

class SetupWindow {
public:
    explicit SetupWindow(HINSTANCE instance, bool enabled);
    ~SetupWindow();

    bool confirm(bool upgrade, const std::function<bool()> &obsRunning);
    void waiting(bool restarting);
    void progress(int step, const std::wstring &message);
    DWORD wait(HANDLE process, const std::function<void()> &update = {});
    void finish(bool success, const std::wstring &message);
    bool savePreviews(const std::filesystem::path &directory);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
