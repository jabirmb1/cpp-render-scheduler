#include "JobManager.h"

#include <iostream>

int main() {
    JobManager manager;

    const auto firstId = manager.submitJob(1, 10, 150, 165);
    manager.submitJob(2, 10, 600, 580);
    manager.submitJob(1, 20, 300, 320);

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
