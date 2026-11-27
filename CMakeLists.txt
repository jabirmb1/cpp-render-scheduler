cmake_minimum_required(VERSION 3.16)
project(SchedulerCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(render_jobs STATIC src/JobManager.cpp src/SchedulingPolicies.cpp)
target_include_directories(render_jobs PUBLIC include)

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
endif()
