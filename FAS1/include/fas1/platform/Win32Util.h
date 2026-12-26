#pragma once

#ifdef _WIN32
#include <windows.h>
#include "fas1/core/Types.h"

#include <string>

namespace fas1::platform {

[[nodiscard]] std::wstring formatHResult(HRESULT hr);
[[nodiscard]] std::wstring executableDirectory();
[[nodiscard]] bool getVisibleWindowRect(HWND window, RECT& rect) noexcept;
[[nodiscard]] bool getMonitorRect(HMONITOR monitor, RECT& rect) noexcept;
[[nodiscard]] RectI windowCropOnMonitor(HWND window, const RECT& monitorRect, SizeI desktopSize) noexcept;

} // namespace fas1::platform
#endif
