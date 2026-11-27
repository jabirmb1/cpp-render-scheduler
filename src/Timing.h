#pragma once

#include <chrono>

// Callers validate that start <= end. Intervals spanning the clock epoch can
// exceed the range of steady_clock::duration's integer representation.
inline long double millisecondsBetween(std::chrono::steady_clock::time_point start,
                                       std::chrono::steady_clock::time_point end) {
    using Milliseconds = std::chrono::duration<long double, std::milli>;
    if (start < std::chrono::steady_clock::time_point{} &&
        end >= std::chrono::steady_clock::time_point{}) {
        return (Milliseconds(end.time_since_epoch()) - Milliseconds(start.time_since_epoch())).count();
    }
    return Milliseconds(end - start).count();
}
