#pragma once

#include <string>

enum class JobStatus {
    Pending,
    Running,
    Completed,
    Failed
};

inline std::string statusToString(JobStatus status) {
    switch (status) {
        case JobStatus::Pending:
            return "Pending";
        case JobStatus::Running:
            return "Running";
        case JobStatus::Completed:
            return "Completed";
        case JobStatus::Failed:
            return "Failed";
    }

    return "Unknown";
}

struct RenderJob {
    int frameId;
    int estimatedRenderTime;
    int priority;
    JobStatus status;
};
