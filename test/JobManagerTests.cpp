#include "JobManager.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>

template <typename T>
concept HasActualDuration = requires(T job) { job.actualDurationMs; };

static_assert(!HasActualDuration<JobView>);

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void testSubmission() {
    JobManager manager;
    const auto beforeSubmission = std::chrono::steady_clock::now();
    const auto firstId = manager.submitJob(4, 10, 12.5, 15.25);
    const auto afterSubmission = std::chrono::steady_clock::now();
    const auto secondId = manager.submitJob(4, 20, 1, 1);
    const auto thirdId = manager.submitJob(4, 10, 1, 1);
    check(firstId == 1 && secondId == 2 && thirdId == 3, "IDs must be sequential and unique");
    check(manager.getJobCount() == 3, "Expected three jobs");

    const auto job = manager.getJob(firstId);
    check(job && job->jobId == firstId && job->frameNumber == 4 && job->sequenceId == 10,
          "Expected submitted job identity");
    check(job->estimatedDurationMs == 12.5 && job->actualDurationMs == 15.25,
          "Expected both submitted durations");
    check(job->status == JobStatus::Pending && !job->workerId &&
          !job->startedAt && !job->completedAt, "Expected a newly pending job");
    check(job->submittedAt >= beforeSubmission && job->submittedAt <= afterSubmission,
          "Expected a submission timestamp");

    const auto view = manager.getJobView(firstId);
    check(view && view->jobId == firstId && view->frameNumber == 4 && view->sequenceId == 10 &&
          view->estimatedDurationMs == 12.5 && view->status == JobStatus::Pending &&
          view->submittedAt == job->submittedAt, "Expected scheduling metadata in the view");
    check(!manager.getJob(0) && !manager.getJobView(4), "Expected missing job lookups to fail");
}

void expectInvalidDuration(JobManager& manager, double estimated, double actual) {
    try {
        manager.submitJob(1, 1, estimated, actual);
    } catch (const std::invalid_argument&) {
        return;
    }
    check(false, "Expected an invalid duration to be rejected");
}

void testDurationValidation() {
    JobManager manager;
    const double infinity = std::numeric_limits<double>::infinity();
    const double invalidDurations[] = {0, -1, infinity, -infinity,
                                       std::numeric_limits<double>::quiet_NaN()};
    for (double duration : invalidDurations) {
        expectInvalidDuration(manager, duration, 1);
        expectInvalidDuration(manager, 1, duration);
    }
    check(manager.getJobCount() == 0, "Invalid submissions must leave storage unchanged");
    check(manager.submitJob(1, 1, 1, 1) == 1, "Invalid submissions must not consume IDs");
}

void testStateTransitions() {
    JobManager manager;
    const auto id = manager.submitJob(1, 1, 10, 11);
    check(!manager.updateStatus(0, JobStatus::Running), "Unknown job must not transition");
    check(!manager.updateStatus(id, JobStatus::Pending), "Pending cannot repeat");
    check(!manager.updateStatus(id, JobStatus::Completed), "Pending cannot skip Running");
    const auto pending = manager.getJob(id).value();
    check(pending.status == JobStatus::Pending && !pending.startedAt && !pending.completedAt,
          "Rejected transitions must leave pending job unchanged");

    check(manager.updateStatus(id, JobStatus::Running, 7), "Pending must transition to Running");
    const auto running = manager.getJob(id).value();
    check(running.status == JobStatus::Running && running.workerId == 7 && running.startedAt &&
          *running.startedAt >= running.submittedAt && !running.completedAt,
          "Starting must record the worker and start timestamp");
    check(!manager.updateStatus(id, JobStatus::Running, 8), "Running cannot repeat");
    check(!manager.updateStatus(id, JobStatus::Pending), "Running cannot return to Pending");
    check(!manager.updateStatus(id, JobStatus::Completed, 8), "Completion cannot assign a worker");
    check(manager.updateStatus(id, JobStatus::Completed), "Running must transition to Completed");
    check(!manager.updateStatus(id, JobStatus::Pending), "Completed cannot return to Pending");
    check(!manager.updateStatus(id, JobStatus::Running), "Completed cannot return to Running");
    check(!manager.updateStatus(id, JobStatus::Completed), "Completed cannot repeat");

    const auto completed = manager.getJob(id).value();
    check(completed.status == JobStatus::Completed && completed.workerId == 7 &&
          completed.startedAt == running.startedAt && completed.completedAt &&
          *completed.completedAt >= *running.startedAt && completed.submittedAt == pending.submittedAt,
          "Completion must record its timestamp and preserve prior lifecycle data");

    const auto unassignedId = manager.submitJob(2, 1, 10, 11);
    check(manager.updateStatus(unassignedId, JobStatus::Running) &&
          !manager.getJob(unassignedId).value().workerId, "Worker assignment must be optional");
}

int main() {
    testSubmission();
    testDurationValidation();
    testStateTransitions();
}
