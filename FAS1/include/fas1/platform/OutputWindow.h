#pragma once

#ifdef _WIN32
#include <windows.h>
#include <string>

namespace fas1::platform {

[[nodiscard]] HWND createOutputWindow(HINSTANCE instance, const RECT& monitorRect, std::wstring& error);
[[nodiscard]] bool excludeOutputFromCapture(HWND window, std::wstring& error);
void showOutputWindow(HWND window, const RECT& monitorRect);
void hideOutputWindow(HWND window) noexcept;

} // namespace fas1::platform
#endif
