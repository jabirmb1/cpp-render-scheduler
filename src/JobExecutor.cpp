#include "JobExecutor.h"

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <thread>

ExecutionTiming JobExecutor::execute(const RenderJob& job) {
    using Milliseconds = std::chrono::duration<double, std::milli>;
    if (!std::isfinite(job.actualDurationMs) || job.actualDurationMs <= 0 ||
        job.actualDurationMs > RenderJob::maxActualDurationMs) {
        throw std::invalid_argument("Actual synthetic duration must be positive and at most one hour");
    }
    const auto startedAt = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(Milliseconds(job.actualDurationMs));
    return {startedAt, std::chrono::steady_clock::now()};
}
