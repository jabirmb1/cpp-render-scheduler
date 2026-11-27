#include "JobManager.h"

#include <iostream>

int JobManager::submitJob(int renderTime, int priority) {
    jobs.push_back({nextJobId, renderTime, priority, JobStatus::Pending});
    return nextJobId++;
}

int JobManager::getJobCount() const {
    return static_cast<int>(jobs.size());
}

void JobManager::printAllJobs() const {
    for (const RenderJob& job : jobs) {
        std::cout << " frame: " << job.frameId
                  << " Rendering Time: " << job.estimatedRenderTime
                  << " priority: " << job.priority
                  << " status " << statusToString(job.status) << '\n';
    }
}

bool JobManager::updateStatus(int frameId, JobStatus newStatus) {
    for (RenderJob& job : jobs) {
        if (job.frameId == frameId) {
            job.status = newStatus;
            return true;
        }
    }
    return false;
}
