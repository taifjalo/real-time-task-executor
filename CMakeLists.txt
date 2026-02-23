cmake_minimum_required(VERSION 3.16)
project(real_time_task_executor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(sim_lib STATIC
    src/types.cpp
    src/arm.cpp
    src/fault_monitor.cpp
    src/executor.cpp
)
target_include_directories(sim_lib PUBLIC include)
target_compile_options(sim_lib PRIVATE -Wall -Wextra)

add_executable(rtte src/main.cpp)
target_link_libraries(rtte PRIVATE sim_lib)