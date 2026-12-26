#include "fas1/core/ScalingMath.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
int failures = 0;

void check(const bool condition, const std::string_view name) {
    if (condition) {
        std::cout << "[PASS] " << name << '\n';
    } else {
        std::cerr << "[FAIL] " << name << '\n';
        ++failures;
    }
}

bool near(const double a, const double b, const double epsilon = 0.001) {
    return std::abs(a - b) <= epsilon;
}
}

int main() {
    using namespace fas1;

    const auto fit16x9 = computeFitViewport({1280, 720}, {1920, 1080});
    check(fit16x9.x == 0 && fit16x9.y == 0 && fit16x9.width == 1920 && fit16x9.height == 1080,
          "16:9 source fills 16:9 output");

    const auto fit4x3 = computeFitViewport({640, 480}, {1920, 1080});
    check(fit4x3.width == 1440 && fit4x3.height == 1080 && fit4x3.x == 240 && fit4x3.y == 0,
          "4:3 source is letterboxed without stretching");

    const auto fitInvalid = computeFitViewport({0, 480}, {1920, 1080});
    check(fitInvalid.width == 0 && fitInvalid.height == 0, "invalid source size is rejected");

    const auto clipped = clampRectToBounds({-20, 10, 150, 120}, {100, 100});
    check(clipped.left == 0 && clipped.top == 10 && clipped.right == 100 && clipped.bottom == 100,
          "crop rectangle is clamped to desktop bounds");

    const auto outside = clampRectToBounds({120, 10, 150, 120}, {100, 100});
    check(!outside.valid(), "fully out-of-bounds crop is rejected");

    constexpr std::array<double, 20> timings{
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
        11, 12, 13, 14, 15, 16, 17, 18, 19, 20
    };
    check(near(percentile95(timings), 19.0), "95th percentile uses nearest-rank calculation");
    check(near(percentile95(std::span<const double>{}), 0.0), "empty percentile sample returns zero");

    Settings settings{Profile::Performance, 1.7F};
    settings = sanitizeSettings(settings);
    check(near(settings.sharpness, 1.0), "sharpness is clamped to supported range");
    check(settings.profile == Profile::Performance, "valid profile is preserved");

    std::cout << "\n" << (failures == 0 ? "All core tests passed." : "Some core tests failed.") << '\n';
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
