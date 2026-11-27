#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

enum class VariabilityLevel { Low, High };

struct WorkloadConfig {
    std::size_t jobCount;
    double meanDurationMs;
    VariabilityLevel variability;
    std::uint32_t seed;
};

struct JobSpec {
    int frameNumber;
    int sequenceId;
    double estimatedDurationMs;
    double actualDurationMs;

    bool operator==(const JobSpec&) const = default;
};

// Throws std::invalid_argument for invalid configuration or out-of-range durations.
std::vector<JobSpec> generateWorkload(const WorkloadConfig& config);
