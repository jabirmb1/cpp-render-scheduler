#include "FIFOPolicy.h"
#include "LPTPolicy.h"
#include "Scheduler.h"
#include "WorkloadGenerator.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

void demonstrate(const char* name, std::unique_ptr<SchedulingPolicy> policy,
                 const std::vector<JobSpec>& workload) {
    Scheduler scheduler(std::move(policy));
    for (const auto& job : workload) {
        scheduler.submitJob(job.frameNumber, job.sequenceId,
                            job.estimatedDurationMs, job.actualDurationMs);
    }

    auto jobs = scheduler.run(2);
    std::stable_sort(jobs.begin(), jobs.end(), [](const RenderJob& left, const RenderJob& right) {
        return left.startedAt < right.startedAt;
    });
    std::cout << name << " with two workers\n";
    for (const auto& job : jobs) {
        std::cout << "  Job " << job.jobId << " | sequence " << job.sequenceId
                  << " | frame " << job.frameNumber << " | worker " << job.workerId.value()
                  << " | " << statusToString(job.status) << '\n';
    }
}

int main() {
    const auto workload = generateWorkload({6, 25, VariabilityLevel::High, 42});
    demonstrate("FIFO", std::make_unique<FIFOPolicy>(), workload);
    demonstrate("LPT", std::make_unique<LPTPolicy>(), workload);
}
