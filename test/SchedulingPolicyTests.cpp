#include "FIFOPolicy.h"
#include "LPTPolicy.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <tuple>

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool sameView(const JobView& left, const JobView& right) {
    return std::tie(left.jobId, left.frameNumber, left.sequenceId, left.estimatedDurationMs,
                    left.status, left.submittedAt) ==
           std::tie(right.jobId, right.frameNumber, right.sequenceId, right.estimatedDurationMs,
                    right.status, right.submittedAt);
}

int main() {
    using namespace std::chrono_literals;
    const auto submittedAt = std::chrono::steady_clock::time_point{};
    const FIFOPolicy fifo;
    const LPTPolicy lpt;
    const std::array single{JobView{1, 4, 10, 100, JobStatus::Pending, submittedAt}};
    for (const SchedulingPolicy* policy : std::array<const SchedulingPolicy*, 2>{&fifo, &lpt}) {
        check(!policy->selectNextJob({}), "An empty workload must yield no job");
        check(policy->selectNextJob(single) == 1, "A single pending job must be selected");
    }

    std::array jobs{
        single.front(),
        JobView{2, 5, 10, 250, JobStatus::Pending, submittedAt + 1ms},
        JobView{3, 1, 20, 250, JobStatus::Pending, submittedAt + 1ms},
        JobView{4, 2, 20, 250, JobStatus::Pending, submittedAt + 2ms},
    };
    const auto byId = [](const JobView& left, const JobView& right) {
        return left.jobId < right.jobId;
    };
    do {
        const auto original = jobs;
        check(fifo.selectNextJob(jobs) == 1, "FIFO must select the earliest submission");
        check(lpt.selectNextJob(jobs) == 2, "LPT must select the earliest longest job");
        check(fifo.selectNextJob(jobs) == 1 && lpt.selectNextJob(jobs) == 2,
              "Repeated calls must return the same choices");
        check(std::equal(jobs.begin(), jobs.end(), original.begin(), sameView),
              "Selection must preserve every field and the input order");
    } while (std::next_permutation(jobs.begin(), jobs.end(), byId));

    const std::array tiedTimestamps{jobs[2], jobs[1]};
    check(fifo.selectNextJob(tiedTimestamps) == 2, "FIFO must break timestamp ties by ID");
    check(lpt.selectNextJob(tiedTimestamps) == 2, "LPT must break timestamp ties by ID");

    const std::array equalEstimates{jobs[3], jobs[2]};
    check(lpt.selectNextJob(equalEstimates) == 3,
          "Equal estimates at different timestamps must favor the earlier submission");
}
