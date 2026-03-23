#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace sim {

// Time aliases used in simulation.
using Clock        = std::chrono::steady_clock;
using TimePoint    = std::chrono::time_point<Clock>;
using Microseconds = std::chrono::microseconds;
using Milliseconds = std::chrono::milliseconds;

// Id types.
using OperationId = uint32_t;
using ArmId       = uint32_t;

constexpr OperationId INVALID_OP  = 0;
constexpr ArmId       INVALID_ARM = 0;

// Supported operation types.
enum class OperationType {
    WELD,
    ASSEMBLE,
    INSPECT,
    COOLDOWN
};

// Runtime status values.
enum class OperationStatus {
    PENDING,
    BLOCKED,
    READY,
    RUNNING,
    COMPLETED,
    FAILED,
    TIMED_OUT
};

// Arm status.
enum class ArmStatus {
    IDLE,        // idle and waiting for work
    BUSY,        // executing an operation
    FAULTED,     // faulted and requires intervention
    MAINTENANCE  // out of service
};

// Fault classification.
enum class FaultType {
    TIMEOUT,
    OVERLOAD,
    SEQUENCE_ERROR,
    ARM_FAULT
};

// Scheduling policy.
enum class SchedulingPolicy {
    PRIORITY_BASED,  // highest priority first similar to RM in mini rtos
    EDF,             // Earliest Deadline First
    FIFO             // oldest first mainly for diagnostics
};

// Enum to string helpers.
std::string to_string(OperationType t);
std::string to_string(OperationStatus s);
std::string to_string(ArmStatus s);
std::string to_string(FaultType f);
std::string to_string(SchedulingPolicy p);

} // namespace sim
