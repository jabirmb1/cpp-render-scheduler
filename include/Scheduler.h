#pragma once

#include "JobManager.h"
#include "SchedulingPolicy.h"

#include <chrono>
#include <cstddef>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

class WorkerPool;

class Scheduler {
public:
    // The policy runs under the scheduler lock and must not call back into this scheduler.
    explicit Scheduler(std::unique_ptr<SchedulingPolicy> policy);

    std::size_t submitJob(int frameNumber, int sequenceId,
                          double estimatedDurationMs, double actualDurationMs);

    // A scheduler runs one batch. A valid run attempt seals submissions even if it fails.
    std::vector<RenderJob> run(int workerCount);
    std::optional<std::chrono::steady_clock::time_point> getBatchStartedAt() const;

private:
    friend class WorkerPool;

    std::optional<RenderJob> claimNextJob(int workerId);
    void markBatchStarted();
    void completeJob(std::size_t jobId, ExecutionTiming execution);
    void recordFailure(std::exception_ptr error);

    mutable std::mutex mutex;
    JobManager manager;
    std::unique_ptr<const SchedulingPolicy> policy;
    bool started = false;
    std::optional<std::chrono::steady_clock::time_point> batchStartedAt;
    std::exception_ptr failure;
};
