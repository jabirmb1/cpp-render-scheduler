#include "WorkloadGenerator.h"
#include "RenderJob.h"

#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>

std::vector<JobSpec> generateWorkload(const WorkloadConfig& config) {
    if (config.jobCount == 0 || config.jobCount > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("Job count must be positive and fit in an int");
    }
    if (!std::isfinite(config.meanDurationMs) || config.meanDurationMs <= 0 ||
        config.meanDurationMs > RenderJob::maxActualDurationMs) {
        throw std::invalid_argument("Mean duration must be positive, finite, and at most one hour");
    }

    std::uniform_real_distribution<double> sampleWeight;
    switch (config.variability) {
        case VariabilityLevel::Low:
            sampleWeight = std::uniform_real_distribution<double>(0.8, 1.2);
            break;
        case VariabilityLevel::High:
            sampleWeight = std::uniform_real_distribution<double>(0.1, 3.0);
            break;
        default:
            throw std::invalid_argument("Unknown workload variability level");
    }

    std::mt19937 random(config.seed);
    std::vector<double> weights;
    weights.reserve(config.jobCount);
    long double totalWeight = 0;
    for (std::size_t index = 0; index < config.jobCount; ++index) {
        const double weight = sampleWeight(random);
        weights.push_back(weight);
        totalWeight += weight;
    }
    const long double meanWeight = totalWeight / config.jobCount;

    constexpr int framesPerSequence = 100;
    std::vector<JobSpec> jobs;
    jobs.reserve(config.jobCount);
    long double totalDuration = 0;
    for (std::size_t index = 0; index < weights.size(); ++index) {
        const auto duration = static_cast<double>(config.meanDurationMs * (weights[index] / meanWeight));
        if (!std::isfinite(duration) || duration <= 0 || duration > RenderJob::maxActualDurationMs) {
            throw std::invalid_argument("Normalised duration is outside the scheduler's supported range");
        }
        const auto frameNumber = static_cast<int>(index % framesPerSequence) + 1;
        const auto sequenceId = static_cast<int>(index / framesPerSequence) + 1;
        jobs.push_back({frameNumber, sequenceId, duration, duration});
        totalDuration += duration;
    }
    const long double target = static_cast<long double>(config.meanDurationMs) * config.jobCount;
    if (std::abs(totalDuration - target) / target > 1e-12L) {
        throw std::invalid_argument("Normalised durations cannot represent the target work accurately");
    }
    return jobs;
}
