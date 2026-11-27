#include "FIFOPolicy.h"
#include "LPTPolicy.h"
#include "Scheduler.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

template <class Error, class Action>
void expectException(Action action, const char* message) {
    try {
        action();
    } catch (const Error&) {
        return;
    }
    check(false, message);
}

template <class Policy>
class RecordingPolicy final : public SchedulingPolicy {
public:
    explicit RecordingPolicy(std::vector<std::size_t>& selections) : selections(selections) {}

    std::optional<std::size_t> selectNextJob(std::span<const JobView> pending) const override {
        const auto selected = policy.selectNextJob(pending);
        if (selected) {
            selections.push_back(*selected);
        }
        return selected;
    }

private:
    Policy policy;
    std::vector<std::size_t>& selections;
};

void checkCompleted(const std::vector<RenderJob>& jobs,
                    std::vector<std::size_t> selections, int workerCount, std::size_t expectedCount,
                    std::optional<std::chrono::steady_clock::time_point> batchStartedAt) {
    check(batchStartedAt.has_value(), "Expected a shared batch start timestamp");
    check(jobs.size() == expectedCount && selections.size() == expectedCount,
          "Expected one completed snapshot and one claim per submitted job");
    std::sort(selections.begin(), selections.end());
    for (std::size_t index = 0; index < jobs.size(); ++index) {
        const auto& job = jobs[index];
        check(job.jobId == index + 1 && selections[index] == job.jobId,
              "Every job must be claimed exactly once");
        check(job.status == JobStatus::Completed, "All jobs must complete");
        check(job.workerId && *job.workerId >= 1 && *job.workerId <= workerCount,
              "Every completed job must have a valid worker");
        check(job.startedAt && job.completedAt && job.execution &&
              job.submittedAt <= *batchStartedAt && *batchStartedAt <= *job.startedAt &&
              *job.startedAt <= job.execution->startedAt &&
              job.execution->startedAt <= job.execution->endedAt &&
              job.execution->endedAt <= *job.completedAt,
              "Expected batch release, claim, execution and completion in order");
    }
}

template <class Policy>
void testSingleWorker(const std::vector<std::size_t>& expectedOrder) {
    std::vector<std::size_t> selections;
    Scheduler scheduler(std::make_unique<RecordingPolicy<Policy>>(selections));
    scheduler.submitJob(1, 1, 10, 3);
    scheduler.submitJob(2, 1, 30, 1);
    scheduler.submitJob(3, 1, 30, 2);
    scheduler.submitJob(4, 1, 20, 4);
    const auto jobs = scheduler.run(1);
    checkCompleted(jobs, selections, 1, 4, scheduler.getBatchStartedAt());
    check(selections == expectedOrder, "Single-worker selections must follow the configured policy");
    for (std::size_t index = 1; index < selections.size(); ++index) {
        const auto& previous = jobs[selections[index - 1] - 1];
        const auto& current = jobs[selections[index] - 1];
        check(*previous.completedAt <= *current.startedAt, "A worker must finish before claiming again");
    }
}

void testConcurrent() {
    std::vector<std::size_t> selections;
    Scheduler scheduler(std::make_unique<RecordingPolicy<LPTPolicy>>(selections));
    scheduler.submitJob(1, 1, 1, 200);
    scheduler.submitJob(2, 1, 1, 200);
    const auto jobs = scheduler.run(4);
    checkCompleted(jobs, selections, 4, 2, scheduler.getBatchStartedAt());
    check(jobs[0].workerId != jobs[1].workerId &&
          jobs[0].execution->startedAt < jobs[1].execution->endedAt &&
          jobs[1].execution->startedAt < jobs[0].execution->endedAt,
          "Expected two workers to execute overlapping jobs");

    for (int batch = 0; batch < 20; ++batch) {
        selections.clear();
        Scheduler repeated(std::make_unique<RecordingPolicy<FIFOPolicy>>(selections));
        for (int frame = 1; frame <= 16; ++frame) {
            repeated.submitJob(frame, 1, frame, 1);
        }
        const auto completed = repeated.run(4);
        checkCompleted(completed, selections, 4, 16, repeated.getBatchStartedAt());
    }
}

class ThrowingPolicy final : public SchedulingPolicy {
public:
    std::optional<std::size_t> selectNextJob(std::span<const JobView> pending) const override {
        if (pending.front().jobId == 1) {
            return 1;
        }
        throw std::runtime_error("Policy failed");
    }
};

class InvalidPolicy final : public SchedulingPolicy {
public:
    std::optional<std::size_t> selectNextJob(std::span<const JobView>) const override {
        return 0;
    }
};

void testBatchRulesAndFailure() {
    Scheduler empty(std::make_unique<FIFOPolicy>());
    expectException<std::invalid_argument>([&] { empty.run(0); }, "Zero workers must be rejected");
    expectException<std::invalid_argument>([&] { empty.run(-1); }, "Negative workers must be rejected");
    check(!empty.getBatchStartedAt(), "Invalid worker counts must not record a batch start");
    check(empty.run(4).empty(), "An empty batch must return no jobs");
    check(empty.getBatchStartedAt().has_value(), "An empty batch must record a start");
    expectException<std::logic_error>([&] { empty.run(1); }, "A batch cannot run again");
    expectException<std::logic_error>([&] { empty.submitJob(1, 1, 1, 1); },
                                      "A started batch cannot accept submissions");

    Scheduler failing(std::make_unique<ThrowingPolicy>());
    failing.submitJob(1, 1, 1, 10);
    failing.submitJob(2, 1, 1, 10);
    expectException<std::runtime_error>([&] { failing.run(2); },
                                        "A worker exception must reach the caller after joining");
    expectException<std::logic_error>([&] { failing.run(1); }, "A failed batch cannot be retried");

    Scheduler invalid(std::make_unique<InvalidPolicy>());
    invalid.submitJob(1, 1, 1, 1);
    expectException<std::logic_error>([&] { invalid.run(1); }, "An invalid policy claim must fail");
}

int main() {
    testBatchRulesAndFailure();
    testSingleWorker<FIFOPolicy>({1, 2, 3, 4});
    testSingleWorker<LPTPolicy>({2, 3, 4, 1});
    testConcurrent();
}
