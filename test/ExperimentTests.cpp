#include "ExperimentRunner.h"
#include "ResultsExporter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testPlan(ExperimentMode mode, std::size_t workloadCount, std::size_t jobCount, double mean) {
    const auto plan = makeExperimentPlan(mode);
    const auto repeated = makeExperimentPlan(mode);
    check(plan.workloads.size() == workloadCount && plan.runs.size() == workloadCount * 4,
          "Incorrect plan size");
    check(plan.runs == repeated.runs, "Execution order must be reproducible");
    check(!std::is_sorted(plan.runs.begin(), plan.runs.end(), [](const auto& a, const auto& b) {
        return a.runId < b.runId;
    }), "Execution order must be shuffled");

    std::set<std::size_t> runIds;
    std::set<std::pair<std::uint32_t, VariabilityLevel>> workloadKeys;
    std::set<std::tuple<std::size_t, ExperimentPolicy, int>> combinations;
    for (const auto& run : plan.runs) {
        check(runIds.insert(run.runId).second && run.runId >= 1 && run.runId <= plan.runs.size(),
              "Expected a unique run ID");
        check(run.workloadIndex < workloadCount && (run.workerCount == 2 || run.workerCount == 4) &&
              (run.policy == ExperimentPolicy::FIFO || run.policy == ExperimentPolicy::LPT),
              "Invalid run configuration");
        check(combinations.emplace(run.workloadIndex, run.policy, run.workerCount).second,
              "Each comparison must refer to its shared workload exactly once");
    }
    for (std::size_t index = 0; index < workloadCount; ++index) {
        const auto& workload = plan.workloads[index];
        const auto& config = workload.config;
        check(config.seed >= 42 && config.seed < 42 + workloadCount / 2 &&
              (config.variability == VariabilityLevel::Low || config.variability == VariabilityLevel::High) &&
              workloadKeys.emplace(config.seed, config.variability).second, "Incorrect workload key");
        check(config.jobCount == jobCount && config.meanDurationMs == mean &&
              workload.jobs.size() == jobCount && workload.jobs == repeated.workloads[index].jobs,
              "Incorrect or non-reproducible workload specifications");
    }
}

struct TemporaryResults {
    fs::path directory = fs::temp_directory_path() /
        ("scheduler-csv-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    bool created = false;

    ~TemporaryResults() {
        if (created) {
            std::error_code ignored;
            fs::remove(directory / "experiment_results.csv", ignored);
            fs::remove(directory / "job_results.csv", ignored);
            fs::remove(directory, ignored);
        }
    }
};

std::vector<std::string> readLines(const fs::path& path) {
    std::ifstream file(path);
    check(file.is_open(), "Expected an exported CSV file");
    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }
    check(file.eof() && !file.bad(), "Could not read exported CSV");
    return lines;
}

void testExport() {
    TemporaryResults temp;
    ResultsExporter exporter(temp.directory);
    temp.created = true;
    const auto batchStart = std::chrono::steady_clock::time_point{} + 100ms;
    const std::array jobs{
        RenderJob{1, 3, 7, 2.25, 4, JobStatus::Completed, 1, batchStart - 5ms,
                  batchStart + 1ms, batchStart + 7ms, {ExecutionTiming{batchStart + 2ms, batchStart + 6ms}}},
        RenderJob{2, 4, 7, 6.125, 6, JobStatus::Completed, 2, batchStart - 5ms,
                  batchStart + 1ms, batchStart + 10ms, {ExecutionTiming{batchStart + 4ms, batchStart + 8ms}}},
    };
    const auto metrics = collectBatchMetrics(jobs, batchStart, 2);
    exporter.writeRun({4, 0, ExperimentPolicy::LPT, 2}, 1,
                      {2, 5, VariabilityLevel::High, 42}, jobs, batchStart, metrics);
    exporter.writeRun({2, 0, ExperimentPolicy::FIFO, 2}, 2,
                      {2, 5, VariabilityLevel::Low, 43}, jobs, batchStart, metrics);
    exporter.finish();

    const auto batchRows = readLines(temp.directory / "experiment_results.csv");
    const auto jobRows = readLines(temp.directory / "job_results.csv");
    check(batchRows.size() == 3 && jobRows.size() == 5, "Incorrect number of CSV rows");
    check(batchRows[0] == "run_id,run_order,seed,policy,worker_count,job_count,variability,mean_nominal_duration_ms,"
                         "total_nominal_work_ms,nominal_stddev_ms,coefficient_of_variation,makespan_ms,"
                         "mean_waiting_ms,max_waiting_ms,total_observed_execution_ms,worker_occupancy_pct,"
                         "total_idle_ms,throughput_jobs_per_second,nominal_lower_bound_ms", "Incorrect batch header");
    check(jobRows[0] == "run_id,job_id,frame_number,sequence_id,worker_id,estimated_duration_ms,nominal_duration_ms,"
                       "observed_duration_ms,claim_time_ms,execution_start_ms,execution_end_ms,completion_time_ms,"
                       "waiting_time_ms", "Incorrect job header");
    check(jobRows[1] == "4,1,3,7,1,2.25,4,4,1,2,6,7,2" && jobRows[2] == "4,2,4,7,2,6.125,6,4,1,4,8,10,4" &&
          jobRows[3] == "2,1,3,7,1,2.25,4,4,1,2,6,7,2" && jobRows[4] == "2,2,4,7,2,6.125,6,4,1,4,8,10,4",
          "Incorrect exported job values");
    for (std::size_t index = 1; index <= 2; ++index) {
        const std::string prefix = index == 1 ? "4,1,42,LPT,2,2,High," : "2,2,43,FIFO,2,2,Low,";
        check(batchRows[index].starts_with(prefix), "Incorrect exported experiment identifiers");
        std::istringstream values(batchRows[index].substr(prefix.size()));
        for (double expected : {5.0, 10.0, 1.0, 0.2, 10.0, 3.0, 4.0, 8.0, 40.0, 12.0, 200.0, 6.0}) {
            std::string field;
            check(static_cast<bool>(std::getline(values, field, ',')) && std::abs(std::stod(field) - expected) < 1e-12,
                  "Incorrect exported batch value");
        }
        check(values.eof(), "Unexpected extra batch fields");
    }

    bool rejected = false;
    try {
        ResultsExporter duplicate(temp.directory);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    check(rejected && readLines(temp.directory / "experiment_results.csv") == batchRows &&
          readLines(temp.directory / "job_results.csv") == jobRows, "Existing results must be preserved");
}

void testWideClockInterval() {
    TemporaryResults temp;
    ResultsExporter exporter(temp.directory);
    temp.created = true;
    using TimePoint = std::chrono::steady_clock::time_point;
    const auto start = TimePoint::min();
    const auto end = TimePoint::max();
    const std::array jobs{
        RenderJob{1, 1, 1, 1, 1, JobStatus::Completed, 1, start, start, end, ExecutionTiming{start, end}}
    };
    const auto metrics = collectBatchMetrics(jobs, start, 1);
    exporter.writeRun({1, 0, ExperimentPolicy::FIFO, 1}, 1,
                      {1, 1, VariabilityLevel::Low, 42}, jobs, start, metrics);
    exporter.finish();

    const auto rows = readLines(temp.directory / "job_results.csv");
    check(rows.size() == 2, "Expected one exported job");
    std::istringstream fields(rows[1]);
    std::vector<double> values;
    for (std::string field; std::getline(fields, field, ',');) {
        values.push_back(std::stod(field));
    }
    check(values.size() == 13 && metrics.makespanMs > 0 &&
          values[7] == metrics.totalObservedExecutionMs && values[10] == metrics.makespanMs &&
          values[11] == metrics.makespanMs, "Wide clock intervals must export without overflow");
}

int main() {
    try {
        testPlan(ExperimentMode::Pilot, 10, 100, 50);
        testPlan(ExperimentMode::Smoke, 2, 4, 5);
        testExport();
        testWideClockInterval();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
