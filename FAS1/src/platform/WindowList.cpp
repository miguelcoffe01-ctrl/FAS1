#include "fas1/platform/WindowList.h"

#ifdef _WIN32
#include <dwmapi.h>
#include <psapi.h>

#include <algorithm>
#include <cwctype>
#include <vector>
#include <iterator>

namespace fas1::platform {
namespace {

struct EnumContext {
    std::vector<WindowEntry>* results;
    DWORD currentPid;
};

std::wstring processNameForWindow(const DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return L"Processo desconhecido";
    }

    std::vector<wchar_t> buffer(32768, L'\0');
    DWORD size = static_cast<DWORD>(buffer.size());
    std::wstring name = L"Processo desconhecido";
    if (QueryFullProcessImageNameW(process, 0, buffer.data(), &size)) {
        const std::wstring fullPath(buffer.data(), size);
        const auto slash = fullPath.find_last_of(L"\\/");
        name = slash == std::wstring::npos ? fullPath : fullPath.substr(slash + 1);
    }
    CloseHandle(process);
    return name;
}

BOOL CALLBACK enumWindowProc(const HWND window, const LPARAM parameter) {
    auto* context = reinterpret_cast<EnumContext*>(parameter);
    if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr) {
        return TRUE;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == 0 || pid == context->currentPid) {
        return TRUE;
    }

    const LONG_PTR exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    if ((exStyle & WS_EX_TOOLWINDOW) != 0) {
        return TRUE;
    }

    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return TRUE;
    }

    RECT rect{};
    if (GetWindowRect(window, &rect) == FALSE || (rect.right - rect.left) < 320 || (rect.bottom - rect.top) < 240) {
        return TRUE;
    }

    wchar_t title[512]{};
    GetWindowTextW(window, title, static_cast<int>(std::size(title)));
    std::wstring windowTitle(title);
    if (windowTitle.empty()) {
        return TRUE;
    }

    WindowEntry entry;
    entry.handle = window;
    entry.title = std::move(windowTitle);
    entry.process = processNameForWindow(pid);
    context->results->push_back(std::move(entry));
    return TRUE;
}

} // namespace

std::vector<WindowEntry> enumerateGameWindows() {
    std::vector<WindowEntry> results;
    EnumContext context{&results, GetCurrentProcessId()};
    EnumWindows(enumWindowProc, reinterpret_cast<LPARAM>(&context));
    std::sort(results.begin(), results.end(), [](const WindowEntry& a, const WindowEntry& b) {
        return a.title < b.title;
    });
    return results;
}

} // namespace fas1::platform
#endif
