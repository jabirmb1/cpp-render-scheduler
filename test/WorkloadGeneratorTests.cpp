#include "WorkloadGenerator.h"
#include "RenderJob.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void expectInvalid(const WorkloadConfig& config) {
    try {
        generateWorkload(config);
    } catch (const std::invalid_argument&) {
        return;
    }
    check(false, "Expected an invalid workload to be rejected");
}

long double checkWorkload(const WorkloadConfig& config, double minWeight, double maxWeight) {
    const auto jobs = generateWorkload(config);
    check(jobs.size() == config.jobCount, "Incorrect job count");

    std::mt19937 random(config.seed);
    std::uniform_real_distribution<double> sampleWeight(minWeight, maxWeight);
    const long double firstWeight = sampleWeight(random);
    long double total = 0;
    long double squaredDeviation = 0;
    for (std::size_t index = 0; index < jobs.size(); ++index) {
        const auto& job = jobs[index];
        check(job.frameNumber == static_cast<int>(index % 100) + 1 &&
              job.sequenceId == static_cast<int>(index / 100) + 1, "Incorrect frame or sequence ID");
        check(std::isfinite(job.actualDurationMs) && job.actualDurationMs > 0 &&
              job.actualDurationMs <= RenderJob::maxActualDurationMs &&
              job.estimatedDurationMs == job.actualDurationMs, "Incorrect generated duration");
        const long double weight = index == 0 ? firstWeight : sampleWeight(random);
        const long double expectedRatio = weight / firstWeight;
        const long double actualRatio = static_cast<long double>(job.actualDurationMs) /
                                        jobs.front().actualDurationMs;
        check(std::abs(actualRatio - expectedRatio) <= expectedRatio * 1e-12L,
              "Durations must preserve the sampled weights and submission order");
        total += job.actualDurationMs;
        const long double deviation = job.actualDurationMs - config.meanDurationMs;
        squaredDeviation += deviation * deviation;
    }
    const long double target = static_cast<long double>(config.meanDurationMs) * config.jobCount;
    check(std::abs(total - target) <= target * 1e-12L, "Incorrect total nominal work");
    return squaredDeviation / jobs.size();
}

int main() {
    constexpr WorkloadConfig config{256, 37.5, VariabilityLevel::High, 42};
    const auto original = generateWorkload(config);
    check(original == generateWorkload(config), "Identical configurations must reproduce the workload");
    check(original != generateWorkload({256, 37.5, VariabilityLevel::High, 43}),
          "Different seeds must produce different durations for this workload");

    for (std::uint32_t seed : {0u, 1u, 42u, 1001u}) {
        const auto lowVariance = checkWorkload({256, 37.5, VariabilityLevel::Low, seed}, 0.8, 1.2);
        const auto highVariance = checkWorkload({256, 37.5, VariabilityLevel::High, seed}, 0.1, 3.0);
        check(highVariance > lowVariance, "High variability should have greater representative variance");
    }

    const auto cap = RenderJob::maxActualDurationMs;
    check(generateWorkload({1, cap, VariabilityLevel::High, 42}).front().actualDurationMs == cap,
          "One job must receive the configured mean, including the duration limit");
    expectInvalid({0, 1, VariabilityLevel::Low, 42});
    expectInvalid({std::numeric_limits<std::size_t>::max(), 1, VariabilityLevel::Low, 42});
    expectInvalid({1, 0, VariabilityLevel::Low, 42});
    expectInvalid({1, -1, VariabilityLevel::Low, 42});
    expectInvalid({1, std::numeric_limits<double>::infinity(), VariabilityLevel::Low, 42});
    expectInvalid({1, std::numeric_limits<double>::quiet_NaN(), VariabilityLevel::Low, 42});
    expectInvalid({1, cap + 1, VariabilityLevel::Low, 42});
    expectInvalid({1, 1, static_cast<VariabilityLevel>(99), 42});
    expectInvalid({256, cap, VariabilityLevel::High, 42});
}
