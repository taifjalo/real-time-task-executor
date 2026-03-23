#include "types.h"

// Why a separate file for these functions?
//
// If we write them in types.h as inline:
//    Every .cpp that includes types.h will contain a copy of the function.
//    The linker will see multiple definitions and report an error.
//
// Here we define them once only → compiled once only

namespace sim {

std::string to_string(OperationType t) {
    switch (t) {
        case OperationType::WELD:     return "WELD";
        case OperationType::ASSEMBLE: return "ASSEMBLE";
        case OperationType::INSPECT:  return "INSPECT";
        case OperationType::COOLDOWN: return "COOLDOWN";
        default:                      return "UNKNOWN";
    }
}

std::string to_string(OperationStatus s) {
    switch (s) {
        case OperationStatus::PENDING:    return "PENDING";
        case OperationStatus::BLOCKED:    return "BLOCKED";
        case OperationStatus::READY:      return "READY";
        case OperationStatus::RUNNING:    return "RUNNING";
        case OperationStatus::COMPLETED:  return "COMPLETED";
        case OperationStatus::FAILED:     return "FAILED";
        case OperationStatus::TIMED_OUT:  return "TIMED_OUT";
        default:                          return "UNKNOWN";
    }
}

std::string to_string(ArmStatus s) {
    switch (s) {
        case ArmStatus::IDLE:        return "IDLE";
        case ArmStatus::BUSY:        return "BUSY";
        case ArmStatus::FAULTED:     return "FAULTED";
        case ArmStatus::MAINTENANCE: return "MAINTENANCE";
        default:                     return "UNKNOWN";
    }
}

std::string to_string(FaultType f) {
    switch (f) {
        case FaultType::TIMEOUT:        return "TIMEOUT";
        case FaultType::OVERLOAD:       return "OVERLOAD";
        case FaultType::SEQUENCE_ERROR: return "SEQUENCE_ERROR";
        case FaultType::ARM_FAULT:      return "ARM_FAULT";
        default:                        return "UNKNOWN";
    }
}

std::string to_string(SchedulingPolicy p) {
    switch (p) {
        case SchedulingPolicy::PRIORITY_BASED: return "Priority-Based";
        case SchedulingPolicy::EDF:            return "Earliest Deadline First";
        case SchedulingPolicy::FIFO:           return "FIFO";
        default:                               return "UNKNOWN";
    }
}

} // namespace sim
