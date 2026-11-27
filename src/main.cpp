#include "FIFOPolicy.h"
#include "JobManager.h"
#include "LPTPolicy.h"

#include <iostream>
#include <vector>

void printSelectionOrder(const char* name, const SchedulingPolicy& policy,
                         std::vector<JobView> remainingJobs) {
    std::cout << name << " selection order:";
    while (const auto nextId = policy.selectNextJob(remainingJobs)) {
        std::cout << ' ' << *nextId;
        std::erase_if(remainingJobs, [nextId](const JobView& job) {
            return job.jobId == *nextId;
        });
    }
    std::cout << '\n';
}

int main() {
    JobManager manager;

    const auto firstId = manager.submitJob(1, 10, 150, 165);
    const auto secondId = manager.submitJob(2, 10, 600, 580);
    const auto thirdId = manager.submitJob(1, 20, 300, 320);

    const std::vector pendingJobs{manager.getJobView(firstId).value(),
                                  manager.getJobView(secondId).value(),
                                  manager.getJobView(thirdId).value()};
    printSelectionOrder("FIFO", FIFOPolicy{}, pendingJobs);
    printSelectionOrder("LPT", LPTPolicy{}, pendingJobs);
    std::cout << '\n';

    manager.printAllJobs();

    manager.updateStatus(firstId, JobStatus::Running, 1);
    std::cout << "\nAfter starting:\n";
    manager.printAllJobs();

    manager.updateStatus(firstId, JobStatus::Completed);

    std::cout << "\nAfter completing:\n";
    manager.printAllJobs();

    std::cout << "\nTotal jobs: "
              << manager.getJobCount() << "\n";

    return 0;
}
