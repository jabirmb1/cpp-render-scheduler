#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>

enum class JobStatus {
    Pending,
    Running,
    Completed
};

struct ExecutionTiming {
    std::chrono::steady_clock::time_point startedAt;
    std::chrono::steady_clock::time_point endedAt;
};

inline std::string statusToString(JobStatus status) {
    switch (status) {
        case JobStatus::Pending:
            return "Pending";
        case JobStatus::Running:
            return "Running";
        case JobStatus::Completed:
            return "Completed";
    }

    return "Unknown";
}

struct RenderJob {
    static constexpr double maxActualDurationMs = 3'600'000; // One hour, inclusive.

    std::size_t jobId;
    int frameNumber;
    int sequenceId;
    double estimatedDurationMs;
    double actualDurationMs;
    JobStatus status;
    std::optional<int> workerId;
    std::chrono::steady_clock::time_point submittedAt;
    std::optional<std::chrono::steady_clock::time_point> startedAt;
    std::optional<std::chrono::steady_clock::time_point> completedAt;
    std::optional<ExecutionTiming> execution;
};

struct JobView {
    std::size_t jobId;
    int frameNumber;
    int sequenceId;
    double estimatedDurationMs;
    JobStatus status;
    std::chrono::steady_clock::time_point submittedAt;
};
