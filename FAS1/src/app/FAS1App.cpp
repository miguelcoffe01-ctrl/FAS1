#ifdef _WIN32
#include "fas1/capture/DxgiDesktopCapture.h"
#include "fas1/core/ScalingMath.h"
#include "fas1/platform/OutputWindow.h"
#include "fas1/platform/Win32Util.h"
#include "fas1/platform/WindowList.h"
#include "fas1/render/D3D11Upscaler.h"

#include <windows.h>
#include <commctrl.h>
#include <psapi.h>
#include <dwmapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <cwchar>
#include <iterator>
#include <exception>
#include <mutex>
#include <numeric>
#include <new>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "Comctl32.lib")

namespace {
using namespace fas1;

constexpr wchar_t kAppClass[] = L"FAS1_MainWindow";
constexpr UINT WM_APP_ENGINE_READY = WM_APP + 10;
constexpr UINT WM_APP_ENGINE_ERROR = WM_APP + 11;
constexpr UINT WM_APP_ENGINE_STOPPED = WM_APP + 12;
constexpr int HOTKEY_STOP_SCALING = 1;

constexpr int IDC_GAME_LIST = 1001;
constexpr int IDC_REFRESH = 1002;
constexpr int IDC_QUALITY = 1003;
constexpr int IDC_PERFORMANCE = 1004;
constexpr int IDC_SHARPNESS = 1005;
constexpr int IDC_ACTIVATE = 1006;
constexpr int IDC_STOP = 1007;
constexpr int IDC_STATUS = 1008;
constexpr int IDC_SOURCE = 1009;
constexpr int IDC_OUTPUT = 1010;
constexpr int IDC_STATS = 1011;
constexpr int IDC_TEMPORAL = 1012;
constexpr int IDC_SHARPNESS_VALUE = 1013;

struct SharedMetrics {
    std::atomic<double> captureFps{0.0};
    std::atomic<double> processingFps{0.0};
    std::atomic<double> presentationFps{0.0};
    std::atomic<double> averageMs{0.0};
    std::atomic<double> p95Ms{0.0};
    std::atomic<double> cpuPercent{0.0};
    std::atomic<std::uint64_t> captured{0};
    std::atomic<std::uint64_t> processed{0};
    std::atomic<std::uint64_t> presented{0};
    std::atomic<std::uint64_t> workingSet{0};
    std::atomic<int> sourceWidth{0};
    std::atomic<int> sourceHeight{0};
};

HINSTANCE g_instance = nullptr;
HWND g_mainWindow = nullptr;
HWND g_outputWindow = nullptr;
HWND g_gameCombo = nullptr;
HWND g_statusLabel = nullptr;
HWND g_sourceLabel = nullptr;
HWND g_outputLabel = nullptr;
HWND g_statsLabel = nullptr;
HWND g_temporalLabel = nullptr;
HWND g_sharpnessValue = nullptr;
HWND g_activateButton = nullptr;
HWND g_stopButton = nullptr;
HWND g_qualityButton = nullptr;
HWND g_performanceButton = nullptr;
HWND g_sharpnessSlider = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_bodyFont = nullptr;
HFONT g_smallFont = nullptr;
HBRUSH g_backgroundBrush = nullptr;
HBRUSH g_controlBrush = nullptr;

std::vector<platform::WindowEntry> g_windows;
std::thread g_engineThread;
std::atomic<bool> g_stopEngine{false};
std::atomic<bool> g_engineStarting{false};
std::atomic<bool> g_engineActive{false};
std::mutex g_settingsMutex;
Settings g_settings{};
SharedMetrics g_metrics{};
bool g_lastError = false;
bool g_stopHotkeyRegistered = false;

std::mutex g_logMutex;

std::filesystem::path logPath() {
    wchar_t localAppData[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    std::filesystem::path base = length > 0 && length < MAX_PATH
        ? std::filesystem::path(localAppData)
        : std::filesystem::temp_directory_path();
    return base / L"FAS1" / L"logs" / L"fas1.log";
}

void writeLog(const std::wstring& message) {
    std::lock_guard lock(g_logMutex);
    try {
        const auto path = logPath();
        std::filesystem::create_directories(path.parent_path());
        std::wofstream file(path, std::ios::app);
        if (!file) return;
        const auto now = std::chrono::system_clock::now();
        const auto time = std::chrono::system_clock::to_time_t(now);
        tm localTime{};
        localtime_s(&localTime, &time);
        wchar_t stamp[40]{};
        wcsftime(stamp, std::size(stamp), L"%Y-%m-%d %H:%M:%S", &localTime);
        file << L"[" << stamp << L"] " << message << L"\n";
    } catch (...) {
        // Logging must never crash the capture/processing path.
    }
}

HWND createLabel(const wchar_t* text, const int x, const int y, const int width, const int height,
                 const int id = 0, HFONT font = nullptr) {
    HWND label = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
        x, y, width, height, g_mainWindow, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance, nullptr);
    if (font) SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return label;
}

HWND createButton(const wchar_t* text, const int id, const int x, const int y, const int width, const int height) {
    HWND button = CreateWindowExW(0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, width, height, g_mainWindow,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance, nullptr);
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(g_bodyFont), TRUE);
    return button;
}

void setStatus(const std::wstring& status) {
    if (g_statusLabel) SetWindowTextW(g_statusLabel, status.c_str());
}

void refreshWindowList() {
    g_windows = platform::enumerateGameWindows();
    SendMessageW(g_gameCombo, CB_RESETCONTENT, 0, 0);
    for (std::size_t index = 0; index < g_windows.size(); ++index) {
        const auto& entry = g_windows[index];
        std::wstring display = entry.title + L"  —  " + entry.process;
        const LRESULT item = SendMessageW(g_gameCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(display.c_str()));
        if (item != CB_ERR && item != CB_ERRSPACE) {
            SendMessageW(g_gameCombo, CB_SETITEMDATA, static_cast<WPARAM>(item), reinterpret_cast<LPARAM>(entry.handle));
        }
    }
    if (!g_windows.empty()) SendMessageW(g_gameCombo, CB_SETCURSEL, 0, 0);
}

HWND selectedGameWindow() {
    const LRESULT index = SendMessageW(g_gameCombo, CB_GETCURSEL, 0, 0);
    if (index == CB_ERR) return nullptr;
    return reinterpret_cast<HWND>(SendMessageW(g_gameCombo, CB_GETITEMDATA, static_cast<WPARAM>(index), 0));
}

void updateProfileButtons() {
    InvalidateRect(g_qualityButton, nullptr, TRUE);
    InvalidateRect(g_performanceButton, nullptr, TRUE);
}

void stopEngine(const bool userRequested) {
    g_stopEngine.store(true, std::memory_order_release);
    if (g_engineThread.joinable()) g_engineThread.join();
    g_engineActive.store(false, std::memory_order_release);
    g_engineStarting.store(false, std::memory_order_release);
    platform::hideOutputWindow(g_outputWindow);
    if (g_stopButton) EnableWindow(g_stopButton, FALSE);
    if (g_activateButton) EnableWindow(g_activateButton, TRUE);
    if (userRequested) {
        g_lastError = false;
        setStatus(L"DESATIVADO");
        if (g_mainWindow) {
            ShowWindow(g_mainWindow, SW_RESTORE);
            SetForegroundWindow(g_mainWindow);
        }
        writeLog(L"Scaling desativado pelo usuário.");
    }
}

std::uint64_t fileTimeToUint64(const FILETIME& value) {
    ULARGE_INTEGER time{};
    time.LowPart = value.dwLowDateTime;
    time.HighPart = value.dwHighDateTime;
    return time.QuadPart;
}

void updateProcessMetrics(std::uint64_t& previousCpuTime,
                          std::chrono::steady_clock::time_point& previousCpuWall) {
    PROCESS_MEMORY_COUNTERS_EX memory{};
    memory.cb = sizeof(memory);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory))) {
        g_metrics.workingSet.store(static_cast<std::uint64_t>(memory.WorkingSetSize), std::memory_order_relaxed);
    }

    const auto now = std::chrono::steady_clock::now();
    if (now - previousCpuWall < std::chrono::seconds(1)) return;

    FILETIME creation{}, exit{}, kernel{}, user{};
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
        const std::uint64_t cpuTime = fileTimeToUint64(kernel) + fileTimeToUint64(user);
        const auto elapsed100ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(now - previousCpuWall).count() / 100);
        const std::uint64_t cpuDelta = cpuTime >= previousCpuTime ? cpuTime - previousCpuTime : 0;
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        const DWORD processors = std::max<DWORD>(1, info.dwNumberOfProcessors);
        if (elapsed100ns > 0) {
            const double percent = (static_cast<double>(cpuDelta) / static_cast<double>(elapsed100ns)) /
                                   static_cast<double>(processors) * 100.0;
            g_metrics.cpuPercent.store(std::clamp(percent, 0.0, 100.0), std::memory_order_relaxed);
        }
        previousCpuTime = cpuTime;
    }
    previousCpuWall = now;
}

void postEngineError(const std::wstring& error) {
    auto* message = new (std::nothrow) std::wstring(error);
    if (message && !PostMessageW(g_mainWindow, WM_APP_ENGINE_ERROR, 0, reinterpret_cast<LPARAM>(message))) {
        delete message;
    }
}

void runEngine(const HWND targetWindow, const HMONITOR monitor, const RECT monitorRect, const HWND outputWindow) {
    std::wstring error;
    capture::DxgiDesktopCapture capture;
    if (!capture.initialize(monitor, error)) {
        writeLog(L"Erro de inicialização da captura: " + error);
        postEngineError(error);
        PostMessageW(g_mainWindow, WM_APP_ENGINE_STOPPED, 0, 0);
        return;
    }

    const std::wstring shaderPath = (std::filesystem::path(platform::executableDirectory()) /
                                      L"assets" / L"shaders" / L"upscale.hlsl").wstring();
    render::D3D11Upscaler upscaler;
    if (!upscaler.initialize(capture.device(), outputWindow, shaderPath, error)) {
        writeLog(L"Erro de inicialização do renderizador: " + error);
        postEngineError(error);
        PostMessageW(g_mainWindow, WM_APP_ENGINE_STOPPED, 0, 0);
        return;
    }

    writeLog(L"Engine inicializada. Captura DXGI + shader espacial D3D11.");
    PostMessageW(g_mainWindow, WM_APP_ENGINE_READY, 0, 0);

    using Clock = std::chrono::steady_clock;
    auto fpsWindowStart = Clock::now();
    auto cpuWall = Clock::now();
    std::uint64_t previousCpuTime = 0;
    FILETIME initialCreation{}, initialExit{}, initialKernel{}, initialUser{};
    if (GetProcessTimes(GetCurrentProcess(), &initialCreation, &initialExit, &initialKernel, &initialUser)) {
        previousCpuTime = fileTimeToUint64(initialKernel) + fileTimeToUint64(initialUser);
    }
    std::uint64_t captureCount = 0;
    std::uint64_t processingCount = 0;
    std::uint64_t presentationCount = 0;
    std::vector<double> recentTimes;
    recentTimes.reserve(120);

    while (!g_stopEngine.load(std::memory_order_acquire)) {
        const auto acquireStatus = capture.acquireFrame(40, error);
        if (acquireStatus == capture::CaptureStatus::Timeout) {
            updateProcessMetrics(previousCpuTime, cpuWall);
            continue;
        }
        if (acquireStatus == capture::CaptureStatus::Error) {
            writeLog(L"Erro durante captura: " + error);
            postEngineError(error);
            break;
        }
        ++captureCount;
        g_metrics.captured.fetch_add(1, std::memory_order_relaxed);

        if (!IsWindow(targetWindow)) {
            error = L"A janela selecionada foi encerrada. Selecione o jogo novamente.";
            postEngineError(error);
            break;
        }

        const SizeI desktopSize = capture.desktopSize();
        const RectI crop = platform::windowCropOnMonitor(targetWindow, monitorRect, desktopSize);
        if (!crop.valid()) {
            // The selected window may be minimized or temporarily outside the monitor.
            updateProcessMetrics(previousCpuTime, cpuWall);
            continue;
        }

        const auto processingStart = Clock::now();
        Settings settings;
        {
            std::lock_guard lock(g_settingsMutex);
            settings = sanitizeSettings(g_settings);
        }
        if (!upscaler.render(capture.frameShaderView(), desktopSize, crop, settings, error)) {
            writeLog(L"Erro no processamento/apresentação: " + error);
            postEngineError(error);
            break;
        }
        const auto processingEnd = Clock::now();
        const double processingMs = std::chrono::duration<double, std::milli>(processingEnd - processingStart).count();
        recentTimes.push_back(processingMs);
        if (recentTimes.size() > 120) recentTimes.erase(recentTimes.begin());
        ++processingCount;
        ++presentationCount;
        g_metrics.processed.fetch_add(1, std::memory_order_relaxed);
        g_metrics.presented.fetch_add(1, std::memory_order_relaxed);
        g_metrics.sourceWidth.store(crop.width(), std::memory_order_relaxed);
        g_metrics.sourceHeight.store(crop.height(), std::memory_order_relaxed);

        const double average = recentTimes.empty() ? 0.0 :
            std::accumulate(recentTimes.begin(), recentTimes.end(), 0.0) / static_cast<double>(recentTimes.size());
        g_metrics.averageMs.store(average, std::memory_order_relaxed);
        g_metrics.p95Ms.store(percentile95(recentTimes), std::memory_order_relaxed);
        updateProcessMetrics(previousCpuTime, cpuWall);

        const auto now = Clock::now();
        const double elapsed = std::chrono::duration<double>(now - fpsWindowStart).count();
        if (elapsed >= 0.75) {
            g_metrics.captureFps.store(static_cast<double>(captureCount) / elapsed, std::memory_order_relaxed);
            g_metrics.processingFps.store(static_cast<double>(processingCount) / elapsed, std::memory_order_relaxed);
            g_metrics.presentationFps.store(static_cast<double>(presentationCount) / elapsed, std::memory_order_relaxed);
            captureCount = processingCount = presentationCount = 0;
            fpsWindowStart = now;
        }
    }

    writeLog(L"Thread de processamento encerrada.");
    PostMessageW(g_mainWindow, WM_APP_ENGINE_STOPPED, 0, 0);
}

void activateScaling() {
    if (g_engineThread.joinable()) {
        stopEngine(false);
    }
    HWND target = selectedGameWindow();
    if (!g_stopHotkeyRegistered) {
        MessageBoxW(g_mainWindow, L"O atalho global Ctrl+Alt+F10 não pôde ser registrado. Feche o programa que usa esse atalho e tente novamente.", L"FAS1", MB_OK | MB_ICONWARNING);
        return;
    }
    if (!target || !IsWindow(target)) {
        MessageBoxW(g_mainWindow, L"Selecione uma janela de jogo válida na lista.", L"FAS1", MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (IsIconic(target)) {
        MessageBoxW(g_mainWindow, L"Restaure a janela do jogo antes de ativar o FAS1.", L"FAS1", MB_OK | MB_ICONINFORMATION);
        return;
    }
    RECT targetRect{};
    if (!platform::getVisibleWindowRect(target, targetRect)) {
        MessageBoxW(g_mainWindow, L"Não foi possível obter a área visível da janela selecionada.", L"FAS1", MB_OK | MB_ICONWARNING);
        return;
    }
    const HMONITOR monitor = MonitorFromWindow(target, MONITOR_DEFAULTTONEAREST);
    RECT monitorRect{};
    if (!platform::getMonitorRect(monitor, monitorRect)) {
        MessageBoxW(g_mainWindow, L"Não foi possível identificar o monitor do jogo.", L"FAS1", MB_OK | MB_ICONWARNING);
        return;
    }

    std::wstring error;
    // Recreate the output surface for the selected monitor so the swap chain and capture
    // device always belong to the same display adapter.
    if (g_outputWindow) {
        DestroyWindow(g_outputWindow);
        g_outputWindow = nullptr;
    }
    g_outputWindow = platform::createOutputWindow(g_instance, monitorRect, error);
    if (!g_outputWindow) {
        MessageBoxW(g_mainWindow, error.c_str(), L"FAS1", MB_OK | MB_ICONERROR);
        return;
    }
    if (!platform::excludeOutputFromCapture(g_outputWindow, error)) {
        MessageBoxW(g_mainWindow, error.c_str(), L"FAS1", MB_OK | MB_ICONERROR);
        return;
    }

    const int sharpness = static_cast<int>(SendMessageW(g_sharpnessSlider, TBM_GETPOS, 0, 0));
    {
        std::lock_guard lock(g_settingsMutex);
        g_settings.sharpness = static_cast<float>(sharpness) / 100.0F;
    }

    // Hide the control panel so it cannot be captured over the game. The global hotkey
    // brings it back after stopping the output overlay.
    ShowWindow(g_mainWindow, SW_MINIMIZE);
    platform::showOutputWindow(g_outputWindow, monitorRect);
    SetForegroundWindow(target);
    g_stopEngine.store(false, std::memory_order_release);
    g_engineStarting.store(true, std::memory_order_release);
    g_lastError = false;
    g_metrics.captureFps.store(0.0);
    g_metrics.processingFps.store(0.0);
    g_metrics.presentationFps.store(0.0);
    g_metrics.averageMs.store(0.0);
    g_metrics.p95Ms.store(0.0);
    g_metrics.captured.store(0);
    g_metrics.processed.store(0);
    g_metrics.presented.store(0);
    g_metrics.sourceWidth.store(0);
    g_metrics.sourceHeight.store(0);
    setStatus(L"INICIANDO...");
    EnableWindow(g_activateButton, FALSE);
    EnableWindow(g_stopButton, TRUE);
    writeLog(L"Ativação solicitada; perfil e nitidez aplicados à engine.");

    try {
        g_engineThread = std::thread(runEngine, target, monitor, monitorRect, g_outputWindow);
    } catch (const std::exception& exception) {
        platform::hideOutputWindow(g_outputWindow);
        ShowWindow(g_mainWindow, SW_RESTORE);
        EnableWindow(g_activateButton, TRUE);
        EnableWindow(g_stopButton, FALSE);
        setStatus(L"FALHA AO INICIAR THREAD");
        const std::string detail = exception.what();
        const int required = MultiByteToWideChar(CP_UTF8, 0, detail.c_str(), -1, nullptr, 0);
        std::wstring wideDetail;
        if (required > 1) {
            wideDetail.resize(static_cast<std::size_t>(required));
            MultiByteToWideChar(CP_UTF8, 0, detail.c_str(), -1, wideDetail.data(), required);
            if (!wideDetail.empty() && wideDetail.back() == L'\0') wideDetail.pop_back();
        }
        MessageBoxW(g_mainWindow, (L"Não foi possível iniciar a thread de captura. " + wideDetail).c_str(),
                    L"FAS1", MB_OK | MB_ICONERROR);
    }
}

void updateStats() {
    if (!g_statsLabel || !g_sourceLabel || !g_outputLabel) return;
    const double cap = g_metrics.captureFps.load(std::memory_order_relaxed);
    const double proc = g_metrics.processingFps.load(std::memory_order_relaxed);
    const double present = g_metrics.presentationFps.load(std::memory_order_relaxed);
    const double avg = g_metrics.averageMs.load(std::memory_order_relaxed);
    const double p95 = g_metrics.p95Ms.load(std::memory_order_relaxed);
    const double cpu = g_metrics.cpuPercent.load(std::memory_order_relaxed);
    const std::uint64_t memory = g_metrics.workingSet.load(std::memory_order_relaxed);
    const int sourceW = g_metrics.sourceWidth.load(std::memory_order_relaxed);
    const int sourceH = g_metrics.sourceHeight.load(std::memory_order_relaxed);

    wchar_t sourceText[96]{};
    swprintf_s(sourceText, L"ENTRADA  %d × %d", sourceW, sourceH);
    SetWindowTextW(g_sourceLabel, sourceText);

    RECT outputRect{};
    if (g_outputWindow && GetWindowRect(g_outputWindow, &outputRect)) {
        wchar_t outputText[96]{};
        swprintf_s(outputText, L"OUTPUT  %d × %d", outputRect.right - outputRect.left, outputRect.bottom - outputRect.top);
        SetWindowTextW(g_outputLabel, outputText);
    }

    wchar_t statsText[768]{};
    swprintf_s(statsText,
        L"FPS original  N/D (captura externa)       FPS captura  %.1f\n"
        L"FPS processamento  %.1f                      FPS apresentação  %.1f\n"
        L"Tempo médio  %.2f ms                         Percentil 95  %.2f ms\n"
        L"CPU do processo  %.1f%% (estimado)          Memória RAM  %.0f MB\n"
        L"GPU / VRAM  N/D                              Quadros descartados  N/D",
        cap, proc, present, avg, p95, cpu, static_cast<double>(memory) / (1024.0 * 1024.0));
    SetWindowTextW(g_statsLabel, statsText);
}

void drawOwnerButton(const DRAWITEMSTRUCT* draw) {
    if (!draw || draw->CtlType != ODT_BUTTON) return;
    const int id = static_cast<int>(draw->CtlID);
    const bool selectedProfile =
        (id == IDC_QUALITY && g_settings.profile == Profile::Quality) ||
        (id == IDC_PERFORMANCE && g_settings.profile == Profile::Performance);
    const bool pressed = (draw->itemState & ODS_SELECTED) != 0;
    const bool disabled = (draw->itemState & ODS_DISABLED) != 0;

    COLORREF background = RGB(31, 39, 54);
    COLORREF foreground = RGB(226, 233, 245);
    if (id == IDC_ACTIVATE) background = RGB(39, 125, 104);
    if (id == IDC_STOP) background = RGB(79, 48, 59);
    if (selectedProfile) background = RGB(49, 94, 130);
    if (pressed) background = RGB(62, 108, 145);
    if (disabled) {
        background = RGB(35, 39, 47);
        foreground = RGB(115, 124, 139);
    }

    HBRUSH brush = CreateSolidBrush(background);
    HPEN pen = CreatePen(PS_SOLID, 1, selectedProfile ? RGB(99, 177, 220) : background);
    HGDIOBJ oldBrush = SelectObject(draw->hDC, brush);
    HGDIOBJ oldPen = SelectObject(draw->hDC, pen);
    RoundRect(draw->hDC, draw->rcItem.left + 1, draw->rcItem.top + 1,
              draw->rcItem.right - 1, draw->rcItem.bottom - 1, 12, 12);
    SelectObject(draw->hDC, oldBrush);
    SelectObject(draw->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    wchar_t text[128]{};
    GetWindowTextW(draw->hwndItem, text, static_cast<int>(std::size(text)));
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, foreground);
    SelectObject(draw->hDC, g_bodyFont);
    DrawTextW(draw->hDC, text, -1, const_cast<RECT*>(&draw->rcItem), DT_CENTER | DT_VCENTER | DT_WORDBREAK);
}

void createControls() {
    g_titleFont = CreateFontW(-32, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_bodyFont = CreateFontW(-17, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_smallFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    createLabel(L"FAS1", 34, 24, 220, 44, 0, g_titleFont);
    createLabel(L"FULL AI SCALING 1   /   EXTERNAL GAME UPSCALER", 36, 72, 520, 24, 0, g_smallFont);
    g_statusLabel = createLabel(L"DESATIVADO", 690, 42, 168, 28, IDC_STATUS, g_bodyFont);

    createLabel(L"01  /  JANELA DO JOGO", 36, 126, 320, 25, 0, g_bodyFont);
    g_gameCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        36, 158, 650, 250, g_mainWindow, reinterpret_cast<HMENU>(IDC_GAME_LIST), g_instance, nullptr);
    SendMessageW(g_gameCombo, WM_SETFONT, reinterpret_cast<WPARAM>(g_bodyFont), TRUE);
    createButton(L"ATUALIZAR LISTA", IDC_REFRESH, 702, 158, 156, 36);
    g_sourceLabel = createLabel(L"ENTRADA  —", 36, 201, 360, 22, IDC_SOURCE, g_smallFont);
    g_outputLabel = createLabel(L"OUTPUT  resolução nativa do monitor", 500, 201, 358, 22, IDC_OUTPUT, g_smallFont);

    createLabel(L"02  /  PERFIL DE RECONSTRUÇÃO", 36, 247, 420, 25, 0, g_bodyFont);
    g_qualityButton = createButton(L"QUALITY\nMáxima qualidade espacial", IDC_QUALITY, 36, 280, 400, 64);
    g_performanceButton = createButton(L"PERFORMANCE\nMenor custo de processamento", IDC_PERFORMANCE, 458, 280, 400, 64);

    createLabel(L"NITIDEZ ADAPTATIVA", 36, 366, 260, 24, 0, g_bodyFont);
    g_sharpnessValue = createLabel(L"35%", 790, 366, 68, 24, IDC_SHARPNESS_VALUE, g_smallFont);
    g_sharpnessSlider = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS | TBS_HORZ,
        36, 390, 822, 38, g_mainWindow, reinterpret_cast<HMENU>(IDC_SHARPNESS), g_instance, nullptr);
    SendMessageW(g_sharpnessSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(g_sharpnessSlider, TBM_SETPOS, TRUE, 35);

    g_temporalLabel = createLabel(
        L"Temporal / optical flow / IA: ainda não integrados. Para parar durante o jogo: Ctrl + Alt + F10.",
        36, 438, 822, 24, IDC_TEMPORAL, g_smallFont);

    g_activateButton = createButton(L"ACTIVATE SCALING", IDC_ACTIVATE, 36, 484, 400, 54);
    g_stopButton = createButton(L"STOP SCALING", IDC_STOP, 458, 484, 400, 54);
    EnableWindow(g_stopButton, FALSE);

    createLabel(L"03  /  MONITORAMENTO EM TEMPO REAL", 36, 566, 520, 25, 0, g_bodyFont);
    g_statsLabel = createLabel(
        L"FPS original  N/D (captura externa)       FPS captura  —\n"
        L"FPS processamento  —                         FPS apresentação  —\n"
        L"Tempo médio  —                                  Percentil 95  —\n"
        L"CPU do processo  —                             Memória RAM  —\n"
        L"GPU / VRAM  N/D                               Quadros descartados  N/D",
        36, 600, 822, 118, IDC_STATS, g_smallFont);

    refreshWindowList();
    updateProfileButtons();
}

LRESULT CALLBACK mainWindowProc(const HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        g_mainWindow = window;
        createControls();
        g_stopHotkeyRegistered = RegisterHotKey(window, HOTKEY_STOP_SCALING, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F10) != FALSE;
        if (!g_stopHotkeyRegistered) {
            writeLog(L"Não foi possível registrar Ctrl+Alt+F10; a ativação será bloqueada para evitar perda do controle.");
            SetWindowTextW(g_temporalLabel, L"Atalho global indisponível; feche conflitos para ativar o scaling.");
        }
        SetTimer(window, 1, 500, nullptr);
        return 0;

    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        if (id == IDC_REFRESH) {
            refreshWindowList();
            return 0;
        }
        if (id == IDC_QUALITY || id == IDC_PERFORMANCE) {
            {
                std::lock_guard lock(g_settingsMutex);
                g_settings.profile = id == IDC_QUALITY ? Profile::Quality : Profile::Performance;
            }
            updateProfileButtons();
            writeLog(id == IDC_QUALITY ? L"Perfil QUALITY selecionado." : L"Perfil PERFORMANCE selecionado.");
            return 0;
        }
        if (id == IDC_ACTIVATE) {
            activateScaling();
            return 0;
        }
        if (id == IDC_STOP) {
            stopEngine(true);
            return 0;
        }
        break;
    }

    case WM_HSCROLL:
        if (reinterpret_cast<HWND>(lParam) == g_sharpnessSlider) {
            const int value = static_cast<int>(SendMessageW(g_sharpnessSlider, TBM_GETPOS, 0, 0));
            wchar_t text[16]{};
            swprintf_s(text, L"%d%%", value);
            SetWindowTextW(g_sharpnessValue, text);
            std::lock_guard lock(g_settingsMutex);
            g_settings.sharpness = static_cast<float>(value) / 100.0F;
            return 0;
        }
        break;

    case WM_TIMER:
        updateStats();
        return 0;

    case WM_HOTKEY:
        if (wParam == HOTKEY_STOP_SCALING && (g_engineActive.load() || g_engineStarting.load())) {
            stopEngine(true);
        }
        return 0;

    case WM_DRAWITEM:
        drawOwnerButton(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        return TRUE;

    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetBkMode(dc, TRANSPARENT);
        const HWND control = reinterpret_cast<HWND>(lParam);
        if (control == g_statusLabel) {
            SetTextColor(dc, g_engineActive.load() ? RGB(104, 218, 174) : RGB(157, 170, 191));
        } else {
            SetTextColor(dc, RGB(196, 207, 224));
        }
        return reinterpret_cast<LRESULT>(g_backgroundBrush);
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, RGB(228, 235, 246));
        SetBkColor(dc, RGB(25, 32, 45));
        return reinterpret_cast<LRESULT>(g_controlBrush);
    }

    case WM_APP_ENGINE_READY:
        g_engineStarting.store(false, std::memory_order_release);
        g_engineActive.store(true, std::memory_order_release);
        setStatus(L"ATIVO  /  DXGI + D3D11");
        return 0;

    case WM_APP_ENGINE_ERROR: {
        auto* error = reinterpret_cast<std::wstring*>(lParam);
        const std::wstring messageText = error ? *error : L"Erro desconhecido no engine.";
        delete error;
        g_lastError = true;
        g_engineActive.store(false, std::memory_order_release);
        platform::hideOutputWindow(g_outputWindow);
        ShowWindow(g_mainWindow, SW_RESTORE);
        SetForegroundWindow(g_mainWindow);
        setStatus(L"ERRO  /  CONSULTE O LOG");
        MessageBoxW(window, messageText.c_str(), L"FAS1 — erro de execução", MB_OK | MB_ICONERROR);
        return 0;
    }

    case WM_APP_ENGINE_STOPPED:
        g_engineActive.store(false, std::memory_order_release);
        g_engineStarting.store(false, std::memory_order_release);
        if (g_engineThread.joinable()) g_engineThread.join();
        platform::hideOutputWindow(g_outputWindow);
        EnableWindow(g_stopButton, FALSE);
        EnableWindow(g_activateButton, TRUE);
        if (!g_lastError) {
            setStatus(L"DESATIVADO");
            ShowWindow(g_mainWindow, SW_RESTORE);
        }
        return 0;

    case WM_ERASEBKGND: {
        RECT rect{};
        GetClientRect(window, &rect);
        FillRect(reinterpret_cast<HDC>(wParam), &rect, g_backgroundBrush);
        return 1;
    }

    case WM_CLOSE:
        stopEngine(false);
        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        KillTimer(window, 1);
        UnregisterHotKey(window, HOTKEY_STOP_SCALING);
        stopEngine(false);
        if (g_outputWindow) {
            DestroyWindow(g_outputWindow);
            g_outputWindow = nullptr;
        }
        if (g_titleFont) DeleteObject(g_titleFont);
        if (g_bodyFont) DeleteObject(g_bodyFont);
        if (g_smallFont) DeleteObject(g_smallFont);
        if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
        if (g_controlBrush) DeleteObject(g_controlBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    g_instance = instance;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&controls);
    g_backgroundBrush = CreateSolidBrush(RGB(14, 19, 29));
    g_controlBrush = CreateSolidBrush(RGB(25, 32, 45));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = mainWindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g_backgroundBrush;
    wc.lpszClassName = kAppClass;
    if (!RegisterClassExW(&wc)) {
        MessageBoxW(nullptr, L"Não foi possível registrar a janela principal.", L"FAS1", MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND window = CreateWindowExW(0, kAppClass, L"FAS1 — Full AI Scaling 1",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 900, 780,
        nullptr, nullptr, instance, nullptr);
    if (!window) {
        MessageBoxW(nullptr, L"Não foi possível criar a interface do FAS1.", L"FAS1", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);
    writeLog(L"FAS1 iniciado.");

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
#endif
