cmake_minimum_required(VERSION 3.16)
project(SchedulerCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(render_jobs STATIC
    src/JobManager.cpp
    src/SchedulingPolicies.cpp
    src/Scheduler.cpp
    src/WorkerPool.cpp
    src/JobExecutor.cpp
    src/WorkloadGenerator.cpp
    src/MetricsCollector.cpp
    src/ExperimentRunner.cpp
    src/ResultsExporter.cpp
)
target_include_directories(render_jobs PUBLIC include)
target_link_libraries(render_jobs PRIVATE Threads::Threads)

add_executable(SchedulerCpp src/main.cpp)
target_link_libraries(SchedulerCpp PRIVATE render_jobs)

include(CTest)
if(BUILD_TESTING)
    add_executable(JobManagerTests test/JobManagerTests.cpp)
    target_link_libraries(JobManagerTests PRIVATE render_jobs)
    add_test(NAME JobManagerTests COMMAND JobManagerTests)

    add_executable(SchedulingPolicyTests test/SchedulingPolicyTests.cpp)
    target_link_libraries(SchedulingPolicyTests PRIVATE render_jobs)
    add_test(NAME SchedulingPolicyTests COMMAND SchedulingPolicyTests)

    add_executable(SchedulerTests test/SchedulerTests.cpp)
    target_link_libraries(SchedulerTests PRIVATE render_jobs)
    add_test(NAME SchedulerTests COMMAND SchedulerTests)
    set_tests_properties(SchedulerTests PROPERTIES TIMEOUT 30)

    add_executable(WorkloadGeneratorTests test/WorkloadGeneratorTests.cpp)
    target_link_libraries(WorkloadGeneratorTests PRIVATE render_jobs)
    add_test(NAME WorkloadGeneratorTests COMMAND WorkloadGeneratorTests)

    add_executable(MetricsCollectorTests test/MetricsCollectorTests.cpp)
    target_link_libraries(MetricsCollectorTests PRIVATE render_jobs)
    add_test(NAME MetricsCollectorTests COMMAND MetricsCollectorTests)

    add_executable(ExperimentTests test/ExperimentTests.cpp)
    target_link_libraries(ExperimentTests PRIVATE render_jobs)
    add_test(NAME ExperimentTests COMMAND ExperimentTests)
endif()
