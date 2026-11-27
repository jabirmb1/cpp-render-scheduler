#pragma once

#include "RenderJob.h"

#include <cstddef>
#include <optional>
#include <vector>

class JobManager {
public:
    // Throws std::invalid_argument when either duration is non-positive or non-finite.
    std::size_t submitJob(int frameNumber, int sequenceId,
                          double estimatedDurationMs, double actualDurationMs);
    std::size_t getJobCount() const;
    std::optional<RenderJob> getJob(std::size_t jobId) const;
    std::optional<JobView> getJobView(std::size_t jobId) const;
    void printAllJobs() const;
    // A worker can be assigned only when starting a job.
    bool updateStatus(std::size_t jobId, JobStatus newStatus,
                      std::optional<int> workerId = std::nullopt);

private:
    std::vector<RenderJob> jobs;
};
