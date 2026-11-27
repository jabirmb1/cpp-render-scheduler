#pragma once

#include "SchedulingPolicy.h"

class LPTPolicy final : public SchedulingPolicy {
public:
    std::optional<std::size_t> selectNextJob(
        std::span<const JobView> pendingJobs) const override;
};
