#include "fas1/platform/OutputWindow.h"

#ifdef _WIN32
#include <string>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

namespace fas1::platform {
namespace {
constexpr wchar_t kOutputClassName[] = L"FAS1_OutputWindow";

LRESULT CALLBACK outputWindowProc(const HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam) {
    if (message == WM_NCHITTEST) {
        return HTTRANSPARENT; // Let mouse/keyboard focus pass to the game below.
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool registerOutputClass(const HINSTANCE instance) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = outputWindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kOutputClassName;
    if (RegisterClassExW(&wc) != 0) {
        return true;
    }
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
} // namespace

HWND createOutputWindow(const HINSTANCE instance, const RECT& monitorRect, std::wstring& error) {
    if (!registerOutputClass(instance)) {
        error = L"Não foi possível registrar a janela de saída.";
        return nullptr;
    }
    // A layered, transparent top-level window is required for reliable mouse pass-through.
    const DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED;
    HWND window = CreateWindowExW(
        exStyle, kOutputClassName, L"FAS1 Output", WS_POPUP,
        monitorRect.left, monitorRect.top,
        monitorRect.right - monitorRect.left,
        monitorRect.bottom - monitorRect.top,
        nullptr, nullptr, instance, nullptr);
    if (!window) {
        error = L"Não foi possível criar a janela de saída do FAS1.";
        return nullptr;
    }
    if (!SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA)) {
        error = L"Não foi possível habilitar a transparência de entrada da janela de saída.";
        DestroyWindow(window);
        return nullptr;
    }
    return window;
}

bool excludeOutputFromCapture(const HWND window, std::wstring& error) {
    if (!SetWindowDisplayAffinity(window, WDA_EXCLUDEFROMCAPTURE)) {
        error = L"O Windows não permitiu excluir a janela de saída da captura. "
                L"Para evitar captura recursiva, o FAS1 não será ativado. "
                L"É necessário Windows 10 versão 2004 ou posterior.";
        return false;
    }
    return true;
}

void showOutputWindow(const HWND window, const RECT& monitorRect) {
    if (!window) return;
    SetWindowPos(window, HWND_TOPMOST,
        monitorRect.left, monitorRect.top,
        monitorRect.right - monitorRect.left,
        monitorRect.bottom - monitorRect.top,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

void hideOutputWindow(const HWND window) noexcept {
    if (window) ShowWindow(window, SW_HIDE);
}

} // namespace fas1::platform
#endif
