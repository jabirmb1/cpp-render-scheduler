#pragma once

#include "RenderJob.h"

#include <cstddef>
#include <optional>
#include <span>

class SchedulingPolicy {
public:
    virtual ~SchedulingPolicy() = default;

    // Supply pending jobs from one manager. The span can be in any order.
    virtual std::optional<std::size_t> selectNextJob(
        std::span<const JobView> pendingJobs) const = 0;
};
