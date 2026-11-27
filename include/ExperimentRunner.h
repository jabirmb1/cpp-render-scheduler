#pragma once

#include "WorkloadGenerator.h"

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <vector>

enum class ExperimentMode { Pilot, Smoke };
enum class ExperimentPolicy { FIFO, LPT };

struct ExperimentWorkload {
    WorkloadConfig config;
    std::vector<JobSpec> jobs;
};

struct ExperimentRun {
    std::size_t runId;
    std::size_t workloadIndex;
    ExperimentPolicy policy;
    int workerCount;

    bool operator==(const ExperimentRun&) const = default;
};

struct ExperimentPlan {
    std::vector<ExperimentWorkload> workloads;
    std::vector<ExperimentRun> runs; // In execution order.
};

ExperimentPlan makeExperimentPlan(ExperimentMode mode);
void runExperiments(ExperimentMode mode, const std::filesystem::path& outputDirectory,
                    std::ostream& progress);
