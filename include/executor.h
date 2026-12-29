#pragma once

#include "types.h"
#include "operation.h"
#include "arm.h"
#include "fault_monitor.h"
#include <vector>
#include <unordered_map>
#include <string>
#include <optional>

namespace sim {

// Simulation config used by the executor loop.
struct ExecutorConfig {
    std::string      name             = "Industrial Cell";
    SchedulingPolicy policy           = SchedulingPolicy::PRIORITY_BASED;
    Microseconds     tick_interval    = Microseconds(1'000);  // 1ms
    Microseconds     sim_duration     = Microseconds(500'000); // 500ms
    uint32_t         fault_threshold  = 3;
    bool             verbose          = true;
};

// Runtime counters collected during simulation.
struct ExecutorStats {
    uint64_t     total_ops_submitted  = 0;
    uint64_t     total_ops_completed  = 0;
    uint64_t     total_ops_failed     = 0;
    uint64_t     total_ops_timeout    = 0;
    uint64_t     total_ops_dropped    = 0;  // no suitable arm found
    uint64_t     total_ops_not_run    = 0;  // still blocked or queued at the end
    uint64_t     total_ticks          = 0;
    Microseconds actual_duration      = Microseconds(0);

    double completion_rate() const {
        if (total_ops_submitted == 0) return 0.0;
        return 100.0 * total_ops_completed / total_ops_submitted;
    }
};

// Main coordinator for arms and operations.
class Executor {
public:
    explicit Executor(ExecutorConfig cfg = {});

    // Register one arm.
    void add_arm(ArmConfig cfg);

    // Submit one operation.
    // Returns false when no compatible arm is available.
    bool submit(OperationControlBlock op);

    // Submit a list of operations.
    void submit_batch(std::vector<OperationControlBlock> ops);

    // Run the simulation loop.
    void run();

    // Print summary report.
    void print_full_report() const;

    const ExecutorStats& stats()  const { return stats_; }
    const FaultMonitor&  monitor() const { return monitor_; }
    const std::vector<Arm>& arms() const { return arms_; }

private:
    // Rebuild callbacks after arm list changes.
    void rebind_fault_callbacks();

    // Check whether dependencies are already completed.
    bool dependencies_met(const OperationControlBlock& op) const;

    // Select arm for this operation.
    Arm* find_arm_for(const OperationControlBlock& op);

    // Retry scheduling for blocked operations.
    void try_dispatch_pending();

    // Process one tick.
    void tick(TimePoint now);

    ExecutorConfig   config_;
    ExecutorStats    stats_;
    FaultMonitor     monitor_;

    std::vector<Arm> arms_;

    // Operations still waiting on dependencies.
    std::vector<OperationControlBlock> pending_ops_;

    // Completed operations indexed by operation id.
    std::unordered_map<OperationId, OperationControlBlock> completed_ops_;
};

} // namespace sim
