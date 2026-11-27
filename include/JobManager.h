#pragma once

#include "RenderJob.h"

#include <cstddef>
#include <optional>
#include <vector>

class JobManager {
public:
    // Both durations must be finite and positive. Actual duration is capped at one hour.
    std::size_t submitJob(int frameNumber, int sequenceId,
                          double estimatedDurationMs, double actualDurationMs);
    std::size_t getJobCount() const;
    std::optional<RenderJob> getJob(std::size_t jobId) const;
    std::optional<JobView> getJobView(std::size_t jobId) const;
    std::vector<JobView> getPendingJobViews() const;
    void printAllJobs() const;
    // A worker can be assigned only when starting a job.
    bool updateStatus(std::size_t jobId, JobStatus newStatus,
                      std::optional<int> workerId = std::nullopt);
    bool completeJob(std::size_t jobId, ExecutionTiming execution);

private:
    std::vector<RenderJob> jobs;
};
