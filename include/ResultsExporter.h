#pragma once

#include "ExperimentRunner.h"
#include "MetricsCollector.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <span>

class ResultsExporter {
public:
    // The output directory must be new. Its parent directories are created if necessary.
    explicit ResultsExporter(const std::filesystem::path& outputDirectory);

    // Pass the same completed snapshots and batch start validated by collectBatchMetrics.
    void writeRun(const ExperimentRun& run, std::size_t runOrder, const WorkloadConfig& config,
                  std::span<const RenderJob> jobs, std::chrono::steady_clock::time_point batchStart,
                  const BatchMetrics& metrics);
    void finish();

private:
    std::filesystem::path batchPath;
    std::filesystem::path jobPath;
    std::ofstream batchFile;
    std::ofstream jobFile;
};
