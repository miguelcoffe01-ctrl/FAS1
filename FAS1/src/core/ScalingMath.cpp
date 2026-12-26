#include "fas1/core/ScalingMath.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace fas1 {

Viewport computeFitViewport(const SizeI source, const SizeI output) noexcept {
    if (source.width <= 0 || source.height <= 0 || output.width <= 0 || output.height <= 0) {
        return {};
    }

    const double scaleX = static_cast<double>(output.width) / static_cast<double>(source.width);
    const double scaleY = static_cast<double>(output.height) / static_cast<double>(source.height);
    const double scale = std::min(scaleX, scaleY);

    const int fittedWidth = std::max(1, static_cast<int>(std::lround(source.width * scale)));
    const int fittedHeight = std::max(1, static_cast<int>(std::lround(source.height * scale)));
    return {
        (output.width - fittedWidth) / 2,
        (output.height - fittedHeight) / 2,
        fittedWidth,
        fittedHeight
    };
}

RectI clampRectToBounds(const RectI rect, const SizeI bounds) noexcept {
    if (bounds.width <= 0 || bounds.height <= 0) {
        return {};
    }
    const RectI clipped{
        std::clamp(rect.left, 0, bounds.width),
        std::clamp(rect.top, 0, bounds.height),
        std::clamp(rect.right, 0, bounds.width),
        std::clamp(rect.bottom, 0, bounds.height)
    };
    return clipped.valid() ? clipped : RectI{};
}

double percentile95(const std::span<const double> samples) noexcept {
    if (samples.empty()) {
        return 0.0;
    }
    std::vector<double> sorted(samples.begin(), samples.end());
    std::sort(sorted.begin(), sorted.end());
    const auto rawIndex = static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(sorted.size())));
    const std::size_t index = std::clamp<std::size_t>(rawIndex, 1U, sorted.size()) - 1U;
    return sorted[index];
}

Settings sanitizeSettings(Settings settings) noexcept {
    settings.sharpness = std::clamp(settings.sharpness, 0.0F, 1.0F);
    if (settings.profile != Profile::Quality && settings.profile != Profile::Performance) {
        settings.profile = Profile::Quality;
    }
    return settings;
}

} // namespace fas1
