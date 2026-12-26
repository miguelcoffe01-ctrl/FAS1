#pragma once

#ifdef _WIN32
#include <windows.h>
#include <string>
#include <vector>

namespace fas1::platform {

struct WindowEntry {
    HWND handle{nullptr};
    std::wstring title;
    std::wstring process;
};

[[nodiscard]] std::vector<WindowEntry> enumerateGameWindows();

} // namespace fas1::platform
#endif
