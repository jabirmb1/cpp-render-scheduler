#pragma once

#include <latch>
#include <thread>
#include <vector>

class Scheduler;

class WorkerPool {
    friend class Scheduler;

    WorkerPool() = default;
    ~WorkerPool();

    static void run(Scheduler& scheduler, int workerCount);

    std::latch startGate{1};
    bool batchReleased = false;
    std::vector<std::thread> threads;
};
