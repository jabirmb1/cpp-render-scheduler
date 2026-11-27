#include "MetricsCollector.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <unordered_set>

namespace {
using TimePoint = std::chrono::steady_clock::time_point;

long double millisecondsBetween(TimePoint start, TimePoint end) {
    using Milliseconds = std::chrono::duration<long double, std::milli>;
    // Subtract in floating point if the interval spans the clock epoch.
    if (start < TimePoint{} && end >= TimePoint{}) {
        return (Milliseconds(end.time_since_epoch()) - Milliseconds(start.time_since_epoch())).count();
    }
    return Milliseconds(end - start).count();
}
}

BatchMetrics collectBatchMetrics(std::span<const RenderJob> jobs, TimePoint batchStartedAt,
                                int workerCount) {
    if (workerCount <= 0) {
        throw std::invalid_argument("Worker count must be positive");
    }

    BatchMetrics metrics;
    const auto workers = static_cast<std::size_t>(workerCount);
    metrics.idleMsByWorker.resize(workers);
    if (jobs.empty()) {
        return metrics;
    }

    auto batchEndedAt = batchStartedAt;
    long double totalWaiting = 0;
    long double totalNominal = 0;
    long double longestNominal = 0;
    long double maxWaiting = 0;
    std::unordered_set<std::size_t> jobIds;
    std::vector<const RenderJob*> executionOrder;
    executionOrder.reserve(jobs.size());

    for (const auto& job : jobs) {
        if (job.status != JobStatus::Completed || !job.workerId || !job.startedAt ||
            !job.completedAt || !job.execution) {
            throw std::invalid_argument("Metrics require complete job snapshots");
        }
        if (job.jobId == 0 || !jobIds.insert(job.jobId).second ||
            *job.workerId < 1 || *job.workerId > workerCount ||
            !std::isfinite(job.actualDurationMs) || job.actualDurationMs <= 0 ||
            job.actualDurationMs > RenderJob::maxActualDurationMs) {
            throw std::invalid_argument("Invalid job ID, worker ID, or nominal duration");
        }
        if (job.submittedAt > batchStartedAt || batchStartedAt > *job.startedAt ||
            *job.startedAt > job.execution->startedAt ||
            job.execution->startedAt > job.execution->endedAt ||
            job.execution->endedAt > *job.completedAt) {
            throw std::invalid_argument("Job timestamps are out of order");
        }

        batchEndedAt = std::max(batchEndedAt, *job.completedAt);
        const auto waiting = millisecondsBetween(batchStartedAt, job.execution->startedAt);
        totalWaiting += waiting;
        maxWaiting = std::max(maxWaiting, waiting);
        totalNominal += job.actualDurationMs;
        longestNominal = std::max(longestNominal, static_cast<long double>(job.actualDurationMs));
        executionOrder.push_back(&job);
    }

    std::sort(executionOrder.begin(), executionOrder.end(), [](const auto* left, const auto* right) {
        return std::tie(left->workerId, left->startedAt, left->completedAt) <
               std::tie(right->workerId, right->startedAt, right->completedAt);
    });
    std::vector<long double> busyMs(workers);
    const RenderJob* previous = nullptr;
    for (const auto* job : executionOrder) {
        if (previous && previous->workerId == job->workerId &&
            *previous->completedAt > *job->startedAt) {
            throw std::invalid_argument("Jobs assigned to the same worker have overlapping lifecycles");
        }
        busyMs[*job->workerId - 1] += millisecondsBetween(job->execution->startedAt,
                                                         job->execution->endedAt);
        previous = job;
    }

    const auto makespan = millisecondsBetween(batchStartedAt, batchEndedAt);
    long double totalObserved = 0;
    long double totalIdle = 0;
    for (std::size_t index = 0; index < workers; ++index) {
        const auto idle = std::max(0.0L, makespan - busyMs[index]);
        metrics.idleMsByWorker[index] = static_cast<double>(idle);
        totalIdle += idle;
        totalObserved += busyMs[index];
    }

    const auto meanNominal = totalNominal / jobs.size();
    long double squaredRelativeDeviations = 0;
    for (const auto& job : jobs) {
        const auto relativeDeviation = (job.actualDurationMs - meanNominal) / meanNominal;
        squaredRelativeDeviations += relativeDeviation * relativeDeviation;
    }
    const auto coefficientOfVariation = std::sqrt(squaredRelativeDeviations / jobs.size());

    metrics.makespanMs = static_cast<double>(makespan);
    metrics.meanWaitingMs = static_cast<double>(totalWaiting / jobs.size());
    metrics.maxWaitingMs = static_cast<double>(maxWaiting);
    metrics.totalNominalExecutionMs = static_cast<double>(totalNominal);
    metrics.totalObservedExecutionMs = static_cast<double>(totalObserved);
    metrics.totalIdleMs = static_cast<double>(totalIdle);
    if (makespan > 0) {
        metrics.workerOccupancy = static_cast<double>(totalObserved / (workers * makespan));
        metrics.throughputJobsPerSecond = static_cast<double>(jobs.size() * 1000.0L / makespan);
    }
    metrics.nominalStdDevMs = static_cast<double>(meanNominal * coefficientOfVariation);
    metrics.nominalCoefficientOfVariation = static_cast<double>(coefficientOfVariation);
    metrics.nominalMakespanLowerBoundMs = static_cast<double>(std::max(totalNominal / workers, longestNominal));
    return metrics;
}
