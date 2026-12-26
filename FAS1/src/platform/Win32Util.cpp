#include "fas1/platform/Win32Util.h"
#include "fas1/core/ScalingMath.h"

#ifdef _WIN32
#include <dwmapi.h>

#include <filesystem>
#include <vector>
#include <cwchar>
#include <iterator>

namespace fas1::platform {

std::wstring formatHResult(const HRESULT hr) {
    wchar_t* buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(hr), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);

    std::wstring message = L"HRESULT 0x";
    wchar_t hex[16]{};
    swprintf_s(hex, L"%08lX", static_cast<unsigned long>(hr));
    message += hex;
    if (length > 0 && buffer) {
        message += L": ";
        message += buffer;
        LocalFree(buffer);
    }
    return message;
}

std::wstring executableDirectory() {
    std::vector<wchar_t> buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) {
        return L".";
    }
    return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path().wstring();
}

bool getVisibleWindowRect(const HWND window, RECT& rect) noexcept {
    if (!IsWindow(window)) {
        return false;
    }
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect)))) {
        return rect.right > rect.left && rect.bottom > rect.top;
    }
    return GetWindowRect(window, &rect) != FALSE && rect.right > rect.left && rect.bottom > rect.top;
}

bool getMonitorRect(const HMONITOR monitor, RECT& rect) noexcept {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) {
        return false;
    }
    rect = info.rcMonitor;
    return true;
}

RectI windowCropOnMonitor(const HWND window, const RECT& monitorRect, const SizeI desktopSize) noexcept {
    RECT windowRect{};
    if (!getVisibleWindowRect(window, windowRect)) {
        return {};
    }

    RECT intersection{};
    RECT monitorLocal{monitorRect.left, monitorRect.top,
                      monitorRect.left + desktopSize.width,
                      monitorRect.top + desktopSize.height};
    if (!IntersectRect(&intersection, &windowRect, &monitorLocal)) {
        return {};
    }

    const RectI local{
        intersection.left - monitorRect.left,
        intersection.top - monitorRect.top,
        intersection.right - monitorRect.left,
        intersection.bottom - monitorRect.top
    };
    return clampRectToBounds(local, desktopSize);
}

} // namespace fas1::platform
#endif
