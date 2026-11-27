#pragma once

#include "RenderJob.h"

#include <vector>

class JobManager {
public:
    int submitJob(int renderTime, int priority);
    int getJobCount() const;
    void printAllJobs() const;
    bool updateStatus(int frameId, JobStatus newStatus);

private:
    std::vector<RenderJob> jobs;
    int nextJobId = 1;
};
