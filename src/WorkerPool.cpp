#include "WorkerPool.h"
#include "JobExecutor.h"
#include "Scheduler.h"

#include <cstddef>
#include <exception>

WorkerPool::~WorkerPool() {
    if (!batchReleased) {
        // Wake any workers created before startup failed so that they can exit.
        startGate.count_down();
    }
    for (auto& thread : threads) {
        thread.join();
    }
}

void WorkerPool::run(Scheduler& scheduler, int workerCount) {
    WorkerPool pool;
    try {
        pool.threads.reserve(static_cast<std::size_t>(workerCount));
        for (int index = 0; index < workerCount; ++index) {
            pool.threads.emplace_back([&scheduler, &pool, workerId = index + 1] {
                try {
                    pool.startGate.wait();
                    if (!pool.batchReleased) {
                        return;
                    }
                    while (const auto job = scheduler.claimNextJob(workerId)) {
                        const auto execution = JobExecutor::execute(*job);
                        scheduler.completeJob(job->jobId, execution);
                    }
                } catch (...) {
                    scheduler.recordFailure(std::current_exception());
                }
            });
        }
        scheduler.markBatchStarted();
        pool.batchReleased = true;
        pool.startGate.count_down();
    } catch (...) {
        scheduler.recordFailure(std::current_exception());
    }
}
