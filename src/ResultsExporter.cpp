#include "ResultsExporter.h"
#include "Timing.h"

#include <iomanip>
#include <limits>
#include <locale>
#include <stdexcept>
#include <string>

namespace {
void checkFile(const std::ofstream& file, const std::filesystem::path& path) {
    if (!file) {
        throw std::runtime_error("Could not open or write results file: " + path.string());
    }
}

void openCsv(std::ofstream& file, const std::filesystem::path& path, const char* header) {
    file.open(path, std::ios::binary);
    checkFile(file, path);
    file.imbue(std::locale::classic());
    file << std::setprecision(std::numeric_limits<double>::max_digits10) << header << '\n';
    checkFile(file, path);
}

}

ResultsExporter::ResultsExporter(const std::filesystem::path& outputDirectory)
    : batchPath(outputDirectory / "experiment_results.csv"),
      jobPath(outputDirectory / "job_results.csv") {
    if (outputDirectory.empty()) {
        throw std::invalid_argument("An output directory is required");
    }
    auto directory = outputDirectory;
    while (!directory.has_filename() && directory != directory.parent_path()) {
        directory = directory.parent_path();
    }
    if (directory.has_parent_path()) {
        std::filesystem::create_directories(directory.parent_path());
    }
    if (!std::filesystem::create_directory(directory)) {
        throw std::runtime_error("Results directory already exists: " + outputDirectory.string());
    }

    openCsv(batchFile, batchPath,
            "run_id,run_order,seed,policy,worker_count,job_count,variability,mean_nominal_duration_ms,"
            "total_nominal_work_ms,nominal_stddev_ms,coefficient_of_variation,makespan_ms,mean_waiting_ms,"
            "max_waiting_ms,total_observed_execution_ms,worker_occupancy_pct,total_idle_ms,"
            "throughput_jobs_per_second,nominal_lower_bound_ms");
    openCsv(jobFile, jobPath,
            "run_id,job_id,frame_number,sequence_id,worker_id,estimated_duration_ms,nominal_duration_ms,"
            "observed_duration_ms,claim_time_ms,execution_start_ms,execution_end_ms,completion_time_ms,waiting_time_ms");
}

void ResultsExporter::writeRun(const ExperimentRun& run, std::size_t runOrder,
                               const WorkloadConfig& config, std::span<const RenderJob> jobs,
                               std::chrono::steady_clock::time_point batchStart, const BatchMetrics& metrics) {
    batchFile << run.runId << ',' << runOrder << ',' << config.seed << ','
              << (run.policy == ExperimentPolicy::FIFO ? "FIFO" : "LPT") << ','
              << run.workerCount << ',' << jobs.size() << ','
              << (config.variability == VariabilityLevel::Low ? "Low" : "High") << ','
              << config.meanDurationMs << ',' << metrics.totalNominalExecutionMs << ','
              << metrics.nominalStdDevMs << ',' << metrics.nominalCoefficientOfVariation << ','
              << metrics.makespanMs << ',' << metrics.meanWaitingMs << ',' << metrics.maxWaitingMs << ','
              << metrics.totalObservedExecutionMs << ',' << metrics.workerOccupancy * 100 << ','
              << metrics.totalIdleMs << ',' << metrics.throughputJobsPerSecond << ','
              << metrics.nominalMakespanLowerBoundMs << '\n';
    checkFile(batchFile, batchPath);

    for (const auto& job : jobs) {
        const auto execution = job.execution.value();
        const auto executionStart = static_cast<double>(millisecondsBetween(batchStart, execution.startedAt));
        jobFile << run.runId << ',' << job.jobId << ',' << job.frameNumber << ',' << job.sequenceId << ','
                << job.workerId.value() << ',' << job.estimatedDurationMs << ',' << job.actualDurationMs << ','
                << static_cast<double>(millisecondsBetween(execution.startedAt, execution.endedAt)) << ','
                << static_cast<double>(millisecondsBetween(batchStart, job.startedAt.value())) << ','
                << executionStart << ','
                << static_cast<double>(millisecondsBetween(batchStart, execution.endedAt)) << ','
                << static_cast<double>(millisecondsBetween(batchStart, job.completedAt.value())) << ','
                << executionStart << '\n';
    }
    checkFile(jobFile, jobPath);
}

void ResultsExporter::finish() {
    batchFile.close();
    jobFile.close();
    checkFile(batchFile, batchPath);
    checkFile(jobFile, jobPath);
}
