#pragma once

#include "types.h"
#include <string>
#include <vector>
#include <functional>

namespace sim {

// Metrics captured while operation runs.
struct OperationStats {
    uint32_t     attempts       = 0;  // total attempts
    uint32_t     retries        = 0;  // retries after failure
    Microseconds actual_exec    = Microseconds(0);  // actual execution time
    Microseconds queue_wait     = Microseconds(0);  // queue wait time
    Microseconds deadline_slack = Microseconds(0);  // remaining time before deadline

    // Slack shows how far from deadline we are.
};

// Static operation config.
struct OperationConfig {
    OperationId  id;
    std::string  name;
    OperationType type;

    int          priority       = 0;
    Microseconds exec_time      = Microseconds(0);  // expected execution time
    Microseconds deadline       = Microseconds(0);  // maximum allowed time
    Microseconds cooldown_after = Microseconds(0);  // mandatory wait after completion

    uint32_t     max_retries    = 2;  // how many times to retry before giving up

    // Operation ids that must complete first.
    std::vector<OperationId> dependencies;

    // Simulated work function.
    std::function<void()> handler;
};

// Mutable runtime state for one operation.
struct OperationControlBlock {
    OperationConfig config;
    OperationStatus status       = OperationStatus::PENDING;
    OperationStats  stats;

    ArmId           assigned_arm = INVALID_ARM;  // assigned execution arm

    TimePoint       enqueue_time;    // system entry time
    TimePoint       start_time;      // actual start time
    TimePoint       completion_time; // completion time
    TimePoint       abs_deadline;    // absolute deadline equals enqueue plus deadline

    uint32_t        retry_count = 0; // retry attempts

    // Helper checks

    // True when deadline passed.
    bool is_overdue(TimePoint now) const {
        return now > abs_deadline;
    }

    // Remaining time before deadline.
    Microseconds time_remaining(TimePoint now) const {
        return std::chrono::duration_cast<Microseconds>(
            abs_deadline - now
        );
    }

    // True when operation already finished.
    bool is_terminal() const {
        return status == OperationStatus::COMPLETED
            || status == OperationStatus::FAILED
            || status == OperationStatus::TIMED_OUT;
    }

    // Retry check.
    bool can_retry() const {
        return status == OperationStatus::FAILED
            && retry_count < config.max_retries;
    }

    // Key used by edf sort.
    int64_t edf_key() const {
        return abs_deadline.time_since_epoch().count();
    }
};

} // namespace sim
