#include "JobManager.h"

#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
JobView makeJobView(const RenderJob& job) {
    return {job.jobId, job.frameNumber, job.sequenceId,
            job.estimatedDurationMs, job.status, job.submittedAt};
}
}

std::size_t JobManager::submitJob(int frameNumber, int sequenceId,
                                  double estimatedDurationMs, double actualDurationMs) {
    if (!std::isfinite(estimatedDurationMs) || estimatedDurationMs <= 0 ||
        !std::isfinite(actualDurationMs) || actualDurationMs <= 0) {
        throw std::invalid_argument("Job durations must be finite and positive");
    }
    if (actualDurationMs > RenderJob::maxActualDurationMs) {
        throw std::invalid_argument("Actual synthetic duration must not exceed one hour");
    }

    const auto jobId = jobs.size() + 1;
    jobs.push_back({jobId, frameNumber, sequenceId, estimatedDurationMs, actualDurationMs,
                    JobStatus::Pending, std::nullopt, std::chrono::steady_clock::now(),
                    std::nullopt, std::nullopt, std::nullopt});
    return jobId;
}

std::size_t JobManager::getJobCount() const {
    return jobs.size();
}

std::optional<RenderJob> JobManager::getJob(std::size_t jobId) const {
    if (jobId == 0 || jobId > jobs.size()) {
        return std::nullopt;
    }
    return jobs[jobId - 1];
}

std::optional<JobView> JobManager::getJobView(std::size_t jobId) const {
    if (jobId == 0 || jobId > jobs.size()) {
        return std::nullopt;
    }
    return makeJobView(jobs[jobId - 1]);
}

std::vector<JobView> JobManager::getPendingJobViews() const {
    std::vector<JobView> pendingJobs;
    for (const auto& job : jobs) {
        if (job.status == JobStatus::Pending) {
            pendingJobs.push_back(makeJobView(job));
        }
    }
    return pendingJobs;
}

void JobManager::printAllJobs() const {
    for (const RenderJob& job : jobs) {
        std::cout << "Job " << job.jobId << " | sequence " << job.sequenceId
                  << " | frame " << job.frameNumber
                  << " | estimated " << job.estimatedDurationMs << " ms"
                  << " | actual (synthetic) " << job.actualDurationMs << " ms"
                  << " | " << statusToString(job.status);
        if (job.workerId) {
            std::cout << " | worker " << *job.workerId;
        }
        std::cout << '\n';
    }
}

bool JobManager::updateStatus(std::size_t jobId, JobStatus newStatus,
                              std::optional<int> workerId) {
    if (jobId == 0 || jobId > jobs.size()) {
        return false;
    }

    RenderJob& job = jobs[jobId - 1];
    if (job.status == JobStatus::Pending && newStatus == JobStatus::Running) {
        job.workerId = workerId;
        job.startedAt = std::chrono::steady_clock::now();
    } else if (job.status == JobStatus::Running && newStatus == JobStatus::Completed &&
               !workerId) {
        job.completedAt = std::chrono::steady_clock::now();
    } else {
        return false;
    }

    job.status = newStatus;
    return true;
}

bool JobManager::completeJob(std::size_t jobId, ExecutionTiming execution) {
    if (jobId == 0 || jobId > jobs.size()) {
        return false;
    }
    auto& job = jobs[jobId - 1];
    if (job.status != JobStatus::Running || !job.startedAt ||
        execution.startedAt < *job.startedAt || execution.endedAt < execution.startedAt ||
        execution.endedAt > std::chrono::steady_clock::now()) {
        return false;
    }
    updateStatus(jobId, JobStatus::Completed);
    job.execution = execution;
    return true;
}
