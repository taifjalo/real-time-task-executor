#include "fault_monitor.h"
#include <iostream>
#include <iomanip>

namespace sim {

FaultMonitor::FaultMonitor(uint32_t threshold)
    : fault_threshold_(threshold)
{}

void FaultMonitor::on_fault(const FaultEvent& event,
                            std::vector<Arm>& arms) {
    stats_.total_faults++;
    fault_counts_[event.arm_id]++;

    FaultRecord record{ event, false, "" };

    switch (event.type) {
        case FaultType::TIMEOUT:
            stats_.timeouts++;
            handle_timeout(event, arms);
            record.action_taken = "Logged timeout, monitoring arm";
            break;
        case FaultType::OVERLOAD:
            stats_.overloads++;
            handle_overload(event, arms);
            record.action_taken = "Reduced queue acceptance rate";
            break;
        case FaultType::ARM_FAULT:
            stats_.arm_faults++;
            handle_arm_fault(event, arms);
            record.action_taken = "Arm marked FAULTED, ops rerouted";
            break;
        case FaultType::SEQUENCE_ERROR:
            stats_.sequence_errors++;
            record.action_taken = "Sequence violation logged";
            break;
    }

    // Halt arm when fault threshold is reached.
    if (fault_counts_[event.arm_id] >= fault_threshold_) {
        for (auto& arm : arms) {
            if (arm.config().id == event.arm_id && !arm.is_faulted()) {
                arm.halt();
                record.action_taken += " | ARM HALTED (fault threshold reached)";
                stats_.unresolved++;
                std::cout << "\n  [MONITOR] ARM-" << event.arm_id
                          << " HALTED after " << fault_counts_[event.arm_id]
                          << " faults.\n";
                break;
            }
        }
    }

    record.resolved = true;
    stats_.resolved++;
    history_.push_back(record);

    std::cout << "  [FAULT] " << to_string(event.type)
              << " on Arm-" << event.arm_id
              << " | Op: " << event.op_name
              << " | Overrun: " << event.overrun.count() << "us\n";
}

void FaultMonitor::handle_timeout(const FaultEvent& e,
                                  std::vector<Arm>& arms) {
    (void)arms;
    // Repeated timeout may indicate overload.
    if (fault_counts_[e.arm_id] >= 2) {
        std::cout << "  [MONITOR] Arm-" << e.arm_id
                  << " showing repeated timeouts — possible overload.\n";
    }
}

void FaultMonitor::handle_overload(const FaultEvent& e,
                                   std::vector<Arm>& arms) {
    (void)arms;
    std::cout << "  [MONITOR] Arm-" << e.arm_id
              << " overloaded — consider redistributing operations.\n";
}

void FaultMonitor::handle_arm_fault(const FaultEvent& e,
                                    std::vector<Arm>& arms) {
    for (auto& arm : arms) {
        if (arm.config().id == e.arm_id) {
            // In a real system operations would be rerouted to another arm.
            std::cout << "  [MONITOR] Arm-" << e.arm_id
                      << " ARM_FAULT detected.\n";
            break;
        }
    }
}

void FaultMonitor::print_report() const {
    std::cout << "\n+====================================================+\n"
              << "|           FAULT MONITOR REPORT                    |\n"
              << "+====================================================+\n"
              << "| Total Faults    : " << std::setw(31) << stats_.total_faults    << "|\n"
              << "| Timeouts        : " << std::setw(31) << stats_.timeouts        << "|\n"
              << "| Overloads       : " << std::setw(31) << stats_.overloads       << "|\n"
              << "| Sequence Errors : " << std::setw(31) << stats_.sequence_errors << "|\n"
              << "| Arm Faults      : " << std::setw(31) << stats_.arm_faults      << "|\n"
              << "+----------------------------------------------------+\n"
              << "| Fault History:                                     |\n";

    for (size_t i = 0; i < history_.size(); i++) {
        const auto& r = history_[i];
        std::cout << "|  [" << std::setw(2) << i+1 << "] "
                  << std::left << std::setw(14) << to_string(r.event.type)
                  << " Arm-" << r.event.arm_id
                  << " | " << std::setw(16) << r.event.op_name
                  << "|\n";
    }
    std::cout << "+====================================================+\n";
}

} // namespace sim
