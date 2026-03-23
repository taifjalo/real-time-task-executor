#pragma once

#include "types.h"
#include "arm.h"
#include <vector>
#include <map>
#include <functional>

namespace sim {

// One logged fault event.
struct FaultRecord {
    FaultEvent   event;
    bool         resolved    = false;
    std::string  action_taken;  // what did we do?
};

// Fault counters.
struct FaultStats {
    uint64_t total_faults    = 0;
    uint64_t timeouts        = 0;
    uint64_t overloads       = 0;
    uint64_t sequence_errors = 0;
    uint64_t arm_faults      = 0;
    uint64_t resolved        = 0;
    uint64_t unresolved      = 0;
};

// Central fault monitor.
class FaultMonitor {
public:
    // Fault threshold per arm.
    explicit FaultMonitor(uint32_t fault_threshold = 3);

    // Receive fault from an arm.
    void on_fault(const FaultEvent& event, std::vector<Arm>& arms);

    // Print fault report.
    void print_report() const;

    const FaultStats& stats() const { return stats_; }

private:
    void handle_timeout(const FaultEvent& e,
                        std::vector<Arm>& arms);
    void handle_overload(const FaultEvent& e,
                         std::vector<Arm>& arms);
    void handle_arm_fault(const FaultEvent& e,
                          std::vector<Arm>& arms);

    uint32_t                      fault_threshold_;
    std::map<ArmId, uint32_t>     fault_counts_;   // fault count by arm id
    std::vector<FaultRecord>      history_;
    FaultStats                    stats_;
};

} // namespace sim
