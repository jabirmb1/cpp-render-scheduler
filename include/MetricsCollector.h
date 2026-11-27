#pragma once

#include "RenderJob.h"

#include <chrono>
#include <span>
#include <vector>

struct BatchMetrics {
    double makespanMs = 0;
    double meanWaitingMs = 0;
    double maxWaitingMs = 0;
    double totalNominalExecutionMs = 0;
    double totalObservedExecutionMs = 0;
    double workerOccupancy = 0;
    double totalIdleMs = 0;
    std::vector<double> idleMsByWorker; // Worker IDs are one-based.
    double throughputJobsPerSecond = 0;
    double nominalStdDevMs = 0;
    double nominalCoefficientOfVariation = 0;
    double nominalMakespanLowerBoundMs = 0;
};

// Collect after the scheduler has joined all workers. Invalid input throws std::invalid_argument.
BatchMetrics collectBatchMetrics(std::span<const RenderJob> jobs,
                                std::chrono::steady_clock::time_point batchStartedAt,
                                int workerCount);
