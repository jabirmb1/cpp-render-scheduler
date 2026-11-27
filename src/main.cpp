#include "FIFOPolicy.h"
#include "LPTPolicy.h"
#include "MetricsCollector.h"
#include "Scheduler.h"
#include "WorkloadGenerator.h"

#include <algorithm>
#include <iomanip>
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

    constexpr int workerCount = 2;
    auto jobs = scheduler.run(workerCount);
    const auto metrics = collectBatchMetrics(jobs, scheduler.getBatchStartedAt().value(), workerCount);
    std::stable_sort(jobs.begin(), jobs.end(), [](const RenderJob& left, const RenderJob& right) {
        return left.startedAt < right.startedAt;
    });
    std::cout << name << " with two workers\n";
    for (const auto& job : jobs) {
        std::cout << "  Job " << job.jobId << " | sequence " << job.sequenceId
                  << " | frame " << job.frameNumber << " | worker " << job.workerId.value()
                  << " | " << statusToString(job.status) << '\n';
    }
    std::cout << std::fixed << std::setprecision(2)
              << "  Makespan: " << metrics.makespanMs << " ms\n"
              << "  Waiting (mean / max): " << metrics.meanWaitingMs << " / " << metrics.maxWaitingMs << " ms\n"
              << "  Execution (nominal / observed): " << metrics.totalNominalExecutionMs
              << " / " << metrics.totalObservedExecutionMs << " ms\n"
              << "  Worker occupancy: " << 100 * metrics.workerOccupancy << "%\n"
              << "  Total idle time: " << metrics.totalIdleMs << " ms\n";
    for (std::size_t index = 0; index < metrics.idleMsByWorker.size(); ++index) {
        std::cout << "  Worker " << index + 1 << " idle: " << metrics.idleMsByWorker[index] << " ms\n";
    }
    std::cout << "  Throughput: " << metrics.throughputJobsPerSecond << " jobs/s\n"
              << "  Nominal standard deviation: " << metrics.nominalStdDevMs << " ms\n"
              << "  Nominal coefficient of variation: " << metrics.nominalCoefficientOfVariation << '\n'
              << "  Nominal makespan lower bound: " << metrics.nominalMakespanLowerBoundMs << " ms\n\n";
}

int main() {
    const auto workload = generateWorkload({6, 25, VariabilityLevel::High, 42});
    demonstrate("FIFO", std::make_unique<FIFOPolicy>(), workload);
    demonstrate("LPT", std::make_unique<LPTPolicy>(), workload);
}
