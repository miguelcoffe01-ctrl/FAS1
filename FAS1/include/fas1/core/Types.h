#pragma once

#include <cstdint>

namespace fas1 {

enum class Profile : std::uint32_t {
    Quality = 0,
    Performance = 1
};

struct SizeI {
    int width{0};
    int height{0};
};

struct RectI {
    int left{0};
    int top{0};
    int right{0};
    int bottom{0};

    [[nodiscard]] int width() const noexcept { return right - left; }
    [[nodiscard]] int height() const noexcept { return bottom - top; }
    [[nodiscard]] bool valid() const noexcept { return width() > 0 && height() > 0; }
};

struct Viewport {
    int x{0};
    int y{0};
    int width{0};
    int height{0};
};

struct Settings {
    Profile profile{Profile::Quality};
    float sharpness{0.35F}; // 0..1
};

struct MetricsSnapshot {
    double captureFps{0.0};
    double processingFps{0.0};
    double presentationFps{0.0};
    double processingAverageMs{0.0};
    double processingP95Ms{0.0};
    double cpuPercent{0.0};
    std::uint64_t framesCaptured{0};
    std::uint64_t framesProcessed{0};
    std::uint64_t framesPresented{0};
    std::uint64_t framesDropped{0};
    std::uint64_t workingSetBytes{0};
};

} // namespace fas1
