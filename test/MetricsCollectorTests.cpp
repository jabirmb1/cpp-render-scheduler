#include "MetricsCollector.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace std::chrono_literals;

constexpr auto batchStart = std::chrono::steady_clock::time_point{} + 100ms;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void near(double actual, double expected, const char* message) {
    check(std::abs(actual - expected) < 1e-9, message);
}

RenderJob completed(std::size_t id, int worker, double nominal, std::chrono::milliseconds claim,
                    std::chrono::milliseconds start, std::chrono::milliseconds end,
                    std::chrono::milliseconds completion) {
    return {id, 1, 1, 99, nominal, JobStatus::Completed, worker, batchStart - 5ms,
            batchStart + claim, batchStart + completion,
            ExecutionTiming{batchStart + start, batchStart + end}};
}

void expectInvalid(std::span<const RenderJob> jobs, int workers = 2) {
    try {
        collectBatchMetrics(jobs, batchStart, workers);
    } catch (const std::invalid_argument&) {
        return;
    }
    check(false, "Expected invalid metric input to be rejected");
}

void testEmptyAndZeroWindow() {
    const auto empty = collectBatchMetrics({}, batchStart, 2);
    check(empty.idleMsByWorker == std::vector<double>{0, 0}, "Empty batch must have zero idle time");
    check(empty.makespanMs == 0 && empty.throughputJobsPerSecond == 0 && empty.workerOccupancy == 0 &&
          empty.totalIdleMs == 0 && empty.nominalCoefficientOfVariation == 0,
          "Empty batch metrics must be zero");

    const std::array jobs{completed(1, 1, 5, 0ms, 0ms, 0ms, 0ms)};
    const auto zero = collectBatchMetrics(jobs, batchStart, 1);
    check(zero.makespanMs == 0 && zero.workerOccupancy == 0 && zero.throughputJobsPerSecond == 0 &&
          zero.nominalMakespanLowerBoundMs == 5, "Zero window must preserve nominal work without division");
}

void testSingleWorker() {
    const std::array jobs{completed(1, 1, 4, 0ms, 1ms, 3ms, 4ms),
                          completed(2, 1, 6, 4ms, 5ms, 9ms, 10ms)};
    const auto metrics = collectBatchMetrics(jobs, batchStart, 1);
    near(metrics.makespanMs, 10, "Incorrect single-worker makespan");
    near(metrics.meanWaitingMs, 3, "Incorrect single-worker mean wait");
    near(metrics.maxWaitingMs, 5, "Incorrect single-worker max wait");
    near(metrics.workerOccupancy, 0.6, "Incorrect single-worker occupancy");
    near(metrics.totalIdleMs, 4, "Incorrect single-worker idle time");
    near(metrics.throughputJobsPerSecond, 200, "Incorrect single-worker throughput");
    near(metrics.nominalStdDevMs, 1, "Incorrect single-worker population standard deviation");
    near(metrics.nominalCoefficientOfVariation, 0.2, "Incorrect single-worker coefficient of variation");
    near(metrics.nominalMakespanLowerBoundMs, 10, "Single-worker lower bound must equal total work");
}

void testMultipleWorkers() {
    const std::array jobs{completed(3, 1, 12, 10ms, 11ms, 14ms, 16ms),
                          completed(2, 2, 8, 3ms, 4ms, 12ms, 14ms),
                          completed(1, 1, 4, 1ms, 2ms, 8ms, 10ms)};
    const auto metrics = collectBatchMetrics(jobs, batchStart, 3);
    near(metrics.makespanMs, 16, "Makespan must end at latest scheduler completion");
    near(metrics.meanWaitingMs, 17.0 / 3, "Mean wait must use executor starts");
    near(metrics.maxWaitingMs, 11, "Max wait must use executor starts");
    near(metrics.totalNominalExecutionMs, 24, "Nominal work must use actual synthetic durations");
    near(metrics.totalObservedExecutionMs, 17, "Observed work must use executor intervals");
    near(metrics.workerOccupancy, 17.0 / 48, "Occupancy must account for all workers");
    check(metrics.idleMsByWorker == std::vector<double>{7, 8, 16}, "Incorrect per-worker idle times");
    near(metrics.totalIdleMs, 31, "Expected total idle time across all workers");
    near(metrics.throughputJobsPerSecond, 187.5, "Incorrect throughput");
    near(metrics.nominalStdDevMs, std::sqrt(32.0 / 3), "Incorrect population standard deviation");
    near(metrics.nominalCoefficientOfVariation, std::sqrt(32.0 / 3) / 8, "Incorrect coefficient of variation");
    near(metrics.nominalMakespanLowerBoundMs, 12, "The longest job must set the lower bound here");
}

void testInvalidInputs() {
    const auto job = completed(1, 1, 4, 1ms, 2ms, 5ms, 6ms);
    expectInvalid({}, 0);
    expectInvalid({}, -1);
    auto invalid = job;
    invalid.status = JobStatus::Running;
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.execution.reset();
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.startedAt.reset();
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.completedAt.reset();
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.workerId.reset();
    expectInvalid(std::array{invalid});
    invalid.workerId = 3;
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.actualDurationMs = std::numeric_limits<double>::quiet_NaN();
    expectInvalid(std::array{invalid});
    invalid = job;
    invalid.submittedAt = batchStart + 1ms;
    expectInvalid(std::array{invalid});
    expectInvalid(std::array{completed(1, 1, 4, -1ms, 2ms, 5ms, 6ms)});
    expectInvalid(std::array{completed(1, 1, 4, 2ms, 1ms, 5ms, 6ms)});
    expectInvalid(std::array{completed(1, 1, 4, 1ms, 5ms, 2ms, 6ms)});
    expectInvalid(std::array{completed(1, 1, 4, 1ms, 2ms, 7ms, 6ms)});
    expectInvalid(std::array{job, job});
    expectInvalid(std::array{job, completed(2, 1, 4, 3ms, 4ms, 6ms, 7ms)});
    expectInvalid(std::array{job, completed(2, 1, 4, 5ms, 6ms, 7ms, 8ms)});
}

int main() {
    testEmptyAndZeroWindow();
    testSingleWorker();
    testMultipleWorkers();
    testInvalidInputs();
}
