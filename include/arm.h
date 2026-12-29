#pragma once

#include "types.h"
#include "operation.h"
#include <queue>
#include <vector>
#include <string>
#include <functional>
#include <optional>

namespace sim {

// Fault event sent from arm to fault monitor.
struct FaultEvent {
    ArmId         arm_id;
    OperationId   op_id;
    std::string   op_name;
    FaultType     type;
    Microseconds  overrun;    // how much deadline overrun occurred
    TimePoint     timestamp;
};

// Arm setup parameters.
struct ArmConfig {
    ArmId       id;
    std::string name;

    // Operation types this arm can handle.
    std::vector<OperationType> accepted_types;

    int  queue_capacity = 20;   // max operations waiting
    bool can_preempt    = false; // can it interrupt a running operation?
};

// Per arm counters.
struct ArmStats {
    uint64_t     total_ops      = 0;
    uint64_t     completed_ops  = 0;
    uint64_t     failed_ops     = 0;
    uint64_t     timeout_ops    = 0;
    Microseconds total_busy     = Microseconds(0);  // total work time
    Microseconds total_idle     = Microseconds(0);  // total wait time

    double utilization(Microseconds total_time) const {
        if (total_time.count() == 0) return 0.0;
        return 100.0 * total_busy.count() / total_time.count();
    }
};

// Worker arm model.
class Arm {
public:
    // Callback used to report faults.
    using FaultCallback = std::function<void(const FaultEvent&)>;

    explicit Arm(ArmConfig cfg);

    // Check supported operation type.
    bool accepts(OperationType type) const;

    // Queue operation and return false if rejected.
    bool enqueue(OperationControlBlock op);

    // Run one arm tick.
    void tick(TimePoint now);

    // Runtime controls.
    void set_fault_callback(FaultCallback cb);
    void set_policy(SchedulingPolicy policy);
    void halt();         // Stop the arm until reset_fault() is called
    void reset_fault();  // Clear fault state

    // Basic getters.
    const ArmConfig& config()  const { return config_; }
    const ArmStats&  stats()   const { return stats_; }
    ArmStatus        status()  const { return status_; }
    int              queue_size() const;
    bool             is_idle()    const { return status_ == ArmStatus::IDLE; }
    bool             is_faulted() const { return status_ == ArmStatus::FAULTED; }

    // Current operation if present.
    std::optional<OperationControlBlock> current_op() const;

    void print_stats(Microseconds total_sim_time) const;

    // Return completed operations and clear internal buffer.
    std::vector<OperationControlBlock> collect_completed();

private:
    // Select next operation based on current policy.
    OperationControlBlock* select_next();

    // Start operation execution.
    void dispatch(OperationControlBlock& op, TimePoint now);

    // Check timeout for active operation.
    void check_timeout(TimePoint now);

    // Finish active operation and update stats.
    void complete_current(TimePoint now);

    // State data.
    ArmConfig        config_;
    ArmStats         stats_;
    ArmStatus        status_ = ArmStatus::IDLE;
    SchedulingPolicy policy_ = SchedulingPolicy::PRIORITY_BASED;

    // Vector queue to allow policy based selection.
    std::vector<OperationControlBlock> queue_;

    // Active operation.
    std::optional<OperationControlBlock> active_op_;

    // Last state change time.
    TimePoint last_state_change_;

    FaultCallback fault_cb_;
    std::vector<OperationControlBlock> completed_ops_internal_; // completed operations waiting for collect
};

}
