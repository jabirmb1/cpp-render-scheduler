#include "Scheduler.h"
#include "WorkerPool.h"

#include <stdexcept>
#include <utility>

Scheduler::Scheduler(std::unique_ptr<SchedulingPolicy> policy)
    : policy(std::move(policy)) {
    if (!this->policy) {
        throw std::invalid_argument("A scheduling policy is required");
    }
}

std::size_t Scheduler::submitJob(int frameNumber, int sequenceId,
                                double estimatedDurationMs, double actualDurationMs) {
    const std::lock_guard lock(mutex);
    if (started) {
        throw std::logic_error("Submissions are closed for this batch");
    }
    return manager.submitJob(frameNumber, sequenceId, estimatedDurationMs, actualDurationMs);
}

std::vector<RenderJob> Scheduler::run(int workerCount) {
    if (workerCount <= 0) {
        throw std::invalid_argument("Worker count must be positive");
    }
    {
        const std::lock_guard lock(mutex);
        if (started) {
            throw std::logic_error("This batch has already started");
        }
        started = true;
        if (manager.getJobCount() == 0) {
            batchStartedAt = std::chrono::steady_clock::now();
            return {};
        }
    }

    WorkerPool::run(*this, workerCount);

    const std::lock_guard lock(mutex);
    if (failure) {
        std::rethrow_exception(failure);
    }
    std::vector<RenderJob> completedJobs;
    completedJobs.reserve(manager.getJobCount());
    for (std::size_t index = 0; index < manager.getJobCount(); ++index) {
        completedJobs.push_back(manager.getJob(index + 1).value());
    }
    return completedJobs;
}

std::optional<std::chrono::steady_clock::time_point> Scheduler::getBatchStartedAt() const {
    const std::lock_guard lock(mutex);
    return batchStartedAt;
}

void Scheduler::markBatchStarted() {
    const std::lock_guard lock(mutex);
    batchStartedAt = std::chrono::steady_clock::now();
}

std::optional<RenderJob> Scheduler::claimNextJob(int workerId) {
    const std::lock_guard lock(mutex);
    if (failure) {
        return std::nullopt;
    }

    const auto pendingJobs = manager.getPendingJobViews();
    if (pendingJobs.empty()) {
        return std::nullopt;
    }

    const auto nextId = policy->selectNextJob(pendingJobs);
    if (!nextId || !manager.updateStatus(*nextId, JobStatus::Running, workerId)) {
        throw std::logic_error("Scheduling policy must select a pending job");
    }
    return manager.getJob(*nextId);
}

void Scheduler::completeJob(std::size_t jobId, ExecutionTiming execution) {
    const std::lock_guard lock(mutex);
    if (!manager.completeJob(jobId, execution)) {
        throw std::logic_error("Completion requires a running job and valid execution timestamps");
    }
}

void Scheduler::recordFailure(std::exception_ptr error) {
    const std::lock_guard lock(mutex);
    if (!failure) {
        failure = std::move(error);
    }
}
