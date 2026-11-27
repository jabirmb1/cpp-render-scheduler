#pragma once

#include "RenderJob.h"

class JobExecutor {
public:
    static ExecutionTiming execute(const RenderJob& job);
};
