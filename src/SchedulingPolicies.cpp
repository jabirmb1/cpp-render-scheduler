#include "FIFOPolicy.h"
#include "LPTPolicy.h"

#include <algorithm>
#include <tuple>

namespace {
bool submittedEarlier(const JobView& left, const JobView& right) {
    // Sequential IDs preserve submission order when clock readings are equal.
    return std::tie(left.submittedAt, left.jobId) < std::tie(right.submittedAt, right.jobId);
}
}

std::optional<std::size_t> FIFOPolicy::selectNextJob(
    std::span<const JobView> pendingJobs) const {
    if (pendingJobs.empty()) {
        return std::nullopt;
    }
    return std::min_element(pendingJobs.begin(), pendingJobs.end(), submittedEarlier)->jobId;
}

std::optional<std::size_t> LPTPolicy::selectNextJob(
    std::span<const JobView> pendingJobs) const {
    if (pendingJobs.empty()) {
        return std::nullopt;
    }
    const auto next = std::min_element(pendingJobs.begin(), pendingJobs.end(),
        [](const JobView& left, const JobView& right) {
            if (left.estimatedDurationMs != right.estimatedDurationMs) {
                return left.estimatedDurationMs > right.estimatedDurationMs;
            }
            return submittedEarlier(left, right);
        });
    return next->jobId;
}
