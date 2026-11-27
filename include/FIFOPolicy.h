#pragma once

#include "SchedulingPolicy.h"

class FIFOPolicy final : public SchedulingPolicy {
public:
    std::optional<std::size_t> selectNextJob(
        std::span<const JobView> pendingJobs) const override;
};
