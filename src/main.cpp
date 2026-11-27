#include "FIFOPolicy.h"
#include "LPTPolicy.h"
#include "Scheduler.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <utility>

void demonstrate(const char* name, std::unique_ptr<SchedulingPolicy> policy) {
    Scheduler scheduler(std::move(policy));
    scheduler.submitJob(1, 10, 20, 25);
    scheduler.submitJob(2, 10, 60, 50);
    scheduler.submitJob(1, 20, 40, 35);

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
    demonstrate("FIFO", std::make_unique<FIFOPolicy>());
    demonstrate("LPT", std::make_unique<LPTPolicy>());
}
