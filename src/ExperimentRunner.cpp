#include "ExperimentRunner.h"
#include "FIFOPolicy.h"
#include "LPTPolicy.h"
#include "ResultsExporter.h"
#include "Scheduler.h"

#include <algorithm>
#include <memory>
#include <ostream>
#include <random>
#include <utility>

ExperimentPlan makeExperimentPlan(ExperimentMode mode) {
    const bool pilot = mode == ExperimentMode::Pilot;
    const std::size_t jobCount = pilot ? 100 : 4;
    const double meanDurationMs = pilot ? 50 : 5;
    const std::uint32_t lastSeed = pilot ? 46 : 42;

    ExperimentPlan plan;
    for (std::uint32_t seed = 42; seed <= lastSeed; ++seed) {
        for (auto variability : {VariabilityLevel::Low, VariabilityLevel::High}) {
            const WorkloadConfig config{jobCount, meanDurationMs, variability, seed};
            const auto workloadIndex = plan.workloads.size();
            plan.workloads.push_back({config, generateWorkload(config)});
            for (auto policy : {ExperimentPolicy::FIFO, ExperimentPolicy::LPT}) {
                for (int workerCount : {2, 4}) {
                    plan.runs.push_back({plan.runs.size() + 1, workloadIndex, policy, workerCount});
                }
            }
        }
    }
    std::mt19937 orderRandom(2026);
    std::shuffle(plan.runs.begin(), plan.runs.end(), orderRandom);
    return plan;
}

void runExperiments(ExperimentMode mode, const std::filesystem::path& outputDirectory,
                    std::ostream& progress) {
    const auto plan = makeExperimentPlan(mode);
    ResultsExporter exporter(outputDirectory);
    std::size_t completedJobs = 0;
    for (std::size_t index = 0; index < plan.runs.size(); ++index) {
        const auto& run = plan.runs[index];
        const auto& workload = plan.workloads[run.workloadIndex];
        const bool fifo = run.policy == ExperimentPolicy::FIFO;
        const bool low = workload.config.variability == VariabilityLevel::Low;
        progress << '[' << index + 1 << '/' << plan.runs.size() << "] Run " << run.runId
                 << " | " << (fifo ? "FIFO" : "LPT") << " | " << run.workerCount << " workers | "
                 << (low ? "Low" : "High") << " | seed " << workload.config.seed << std::endl;

        std::unique_ptr<SchedulingPolicy> policy;
        if (fifo) {
            policy = std::make_unique<FIFOPolicy>();
        } else {
            policy = std::make_unique<LPTPolicy>();
        }
        Scheduler scheduler(std::move(policy));
        for (const auto& job : workload.jobs) {
            scheduler.submitJob(job.frameNumber, job.sequenceId,
                                job.estimatedDurationMs, job.actualDurationMs);
        }
        const auto jobs = scheduler.run(run.workerCount);
        const auto batchStart = scheduler.getBatchStartedAt().value();
        const auto metrics = collectBatchMetrics(jobs, batchStart, run.workerCount);
        exporter.writeRun(run, index + 1, workload.config, jobs, batchStart, metrics);
        completedJobs += jobs.size();
    }
    exporter.finish();
    progress << "Completed " << plan.runs.size() << " experiments and " << completedJobs
             << " jobs. Results written to " << outputDirectory << '\n';
}
