#include "JobManager.h"

#include <iostream>

int main() {
    JobManager manager;

    int firstId = manager.submitJob(150, 2);
    manager.submitJob(600, 1);
    manager.submitJob(300, 3);

    manager.printAllJobs();

    manager.updateStatus(firstId, JobStatus::Completed);

    std::cout << "\nAfter updating:\n";
    manager.printAllJobs();

    std::cout << "\nTotal jobs: "
              << manager.getJobCount() << "\n";

    return 0;
}
