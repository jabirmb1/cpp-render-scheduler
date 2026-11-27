cmake_minimum_required(VERSION 3.16)
project(SchedulerCpp LANGUAGES CXX)

add_executable(SchedulerCpp src/main.cpp src/JobManager.cpp)
target_include_directories(SchedulerCpp PRIVATE include)
set_target_properties(SchedulerCpp PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
