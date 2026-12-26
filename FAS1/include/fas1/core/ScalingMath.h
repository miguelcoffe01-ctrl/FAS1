#pragma once

#include "fas1/core/Types.h"

#include <span>

namespace fas1 {

// Fits an image into an output surface without changing its aspect ratio.
[[nodiscard]] Viewport computeFitViewport(SizeI source, SizeI output) noexcept;

// Intersects a rectangle with [0, bounds.width) x [0, bounds.height).
[[nodiscard]] RectI clampRectToBounds(RectI rect, SizeI bounds) noexcept;

// Returns the nearest-rank 95th percentile. Empty input returns 0.
[[nodiscard]] double percentile95(std::span<const double> samples) noexcept;

[[nodiscard]] Settings sanitizeSettings(Settings settings) noexcept;

} // namespace fas1
