#include "executor.h"
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <thread>

namespace sim {

// basic setup
Executor::Executor(ExecutorConfig cfg)
    : config_(std::move(cfg))
    , monitor_(config_.fault_threshold)
{}

// add arm and keep policy consistent with executor config
void Executor::add_arm(ArmConfig cfg) {
    Arm arm(std::move(cfg));

    arm.set_policy(config_.policy);

    // callback needs access to the final arms list
    // so we push first then rebind all callbacks
    arms_.push_back(std::move(arm));
    rebind_fault_callbacks();
}

void Executor::rebind_fault_callbacks() {
    for (auto& arm : arms_) {
        arm.set_fault_callback([this](const FaultEvent& e) {
            monitor_.on_fault(e, arms_);
        });
    }
}

// submit one operation
bool Executor::submit(OperationControlBlock op) {
    stats_.total_ops_submitted++;

    // initialize timing fields on first submit
    if (op.enqueue_time == TimePoint{}) {
        op.enqueue_time = Clock::now();
    }
    if (op.abs_deadline == TimePoint{}) {
        op.abs_deadline = op.enqueue_time + op.config.deadline;
    }

    // if dependencies are not done yet keep it pending
    if (!op.config.dependencies.empty() && !dependencies_met(op)) {
        op.status = OperationStatus::BLOCKED;
        pending_ops_.push_back(std::move(op));
        return true;
    }

    // choose target arm
    Arm* target = find_arm_for(op);
    if (!target) {
        if (config_.verbose) {
            std::cout << "  [EXECUTOR] No available arm for: "
                      << op.config.name << "\n";
        }
        stats_.total_ops_dropped++;
        return false;
    }

    op.status = OperationStatus::PENDING;
    if (!target->enqueue(std::move(op))) {
        stats_.total_ops_dropped++;  // queue full
        return false;
    }
    return true;
}

void Executor::submit_batch(std::vector<OperationControlBlock> ops) {
    for (auto& op : ops) {
        submit(std::move(op));
    }
}

// check whether all dependency ids already completed
bool Executor::dependencies_met(const OperationControlBlock& op) const {
    for (OperationId dep_id : op.config.dependencies) {
        auto it = completed_ops_.find(dep_id);
        if (it == completed_ops_.end()) return false;
        if (it->second.status != OperationStatus::COMPLETED) return false;
    }
    return true;
}

// simple heuristic: pick the least loaded compatible arm
Arm* Executor::find_arm_for(const OperationControlBlock& op) {
    Arm* best = nullptr;

    for (auto& arm : arms_) {
        if (arm.is_faulted())              continue;
        if (!arm.accepts(op.config.type))  continue;

        if (!best || arm.queue_size() < best->queue_size()) {
            best = &arm;
        }
    }
    return best;
}

// try moving blocked operations into arm queues
void Executor::try_dispatch_pending() {
    auto it = pending_ops_.begin();
    while (it != pending_ops_.end()) {
        if (dependencies_met(*it)) {
            it->status = OperationStatus::PENDING;
            Arm* target = find_arm_for(*it);
            if (target && target->enqueue(*it)) {
                if (config_.verbose) {
                    std::cout << "  [EXECUTOR] Unblocked: "
                              << it->config.name << "\n";
                }
                it = pending_ops_.erase(it);
            } else {
                ++it;
            }
        } else {
            ++it;
        }
    }
}

// one executor tick
void Executor::tick(TimePoint now) {
    stats_.total_ticks++;

    // step 1 run each arm tick
    for (auto& arm : arms_) {
        arm.tick(now);
    }

    // step 2 collect finished operations
    for (auto& arm : arms_) {
        auto finished = arm.collect_completed();
        for (auto& op : finished) {
            completed_ops_[op.config.id] = op;

            if (op.status == OperationStatus::COMPLETED) {
                stats_.total_ops_completed++;
                if (config_.verbose) {
                    auto slack = op.stats.deadline_slack.count();
                    std::cout << "  [DONE] " << std::left << std::setw(20)
                              << op.config.name
                              << " | exec: "  << op.stats.actual_exec.count() << "us"
                              << " | slack: " << slack << "us"
                              << (slack < 0 ? " ⚠ LATE" : " ✓") << "\n";
                }
            } else if (op.status == OperationStatus::TIMED_OUT) {
                stats_.total_ops_timeout++;
            } else if (op.status == OperationStatus::FAILED) {
                stats_.total_ops_failed++;
            }
        }
    }

    // step 3 try pending again
    try_dispatch_pending();
}

// run simulation loop until duration is reached
void Executor::run() {
    if (config_.verbose) {
        std::cout << "\n╔══════════════════════════════════════════════╗\n"
                  << "║   " << std::left << std::setw(43) << config_.name << "║\n"
                  << "║   Policy   : " << std::setw(32)
                  << to_string(config_.policy)  << "║\n"
                  << "║   Duration : " << std::setw(27)
                  << (config_.sim_duration.count() / 1000) << " ms          ║\n"
                  << "║   Arms     : " << std::setw(32) << arms_.size()   << "║\n"
                  << "╚══════════════════════════════════════════════╝\n\n";
    }

    auto sim_start = Clock::now();
    auto sim_end   = sim_start + config_.sim_duration;

    while (Clock::now() < sim_end) {
        tick(Clock::now());

        if (config_.tick_interval > Microseconds(0)) {
            auto end = Clock::now() + config_.tick_interval;
            while (Clock::now() < end) {}  // kept for timing consistency in this simulator
        }
    }

    stats_.actual_duration = std::chrono::duration_cast<Microseconds>(
        Clock::now() - sim_start
    );

    // operations that never got a final result, so that the report adds up
    stats_.total_ops_not_run = pending_ops_.size();
    for (const auto& arm : arms_) {
        stats_.total_ops_not_run += static_cast<uint64_t>(arm.queue_size());
        if (arm.current_op().has_value()) stats_.total_ops_not_run++;
    }
}

// print aggregate report
void Executor::print_full_report() const {
    std::cout << "\n╔══════════════════════════════════════════════╗\n"
              << "║           EXECUTION REPORT                   ║\n"
              << "╠══════════════════════════════════════════════╣\n"
              << "║  Submitted  : " << std::left << std::setw(31)
              << stats_.total_ops_submitted  << "║\n"
              << "║  Completed  : " << std::setw(31)
              << stats_.total_ops_completed  << "║\n"
              << "║  Failed     : " << std::setw(31)
              << stats_.total_ops_failed     << "║\n"
              << "║  Timed Out  : " << std::setw(31)
              << stats_.total_ops_timeout    << "║\n"
              << "║  Dropped    : " << std::setw(31)
              << stats_.total_ops_dropped    << "║\n"
              << "║  Not run    : " << std::setw(31)
              << stats_.total_ops_not_run    << "║\n"
              << "║  Ticks      : " << std::setw(31)
              << stats_.total_ticks          << "║\n"
              << "║  Duration   : " << std::setw(27)
              << (stats_.actual_duration.count() / 1000) << " ms    ║\n"
              << "║  Completion : " << std::setw(27) << std::fixed
              << std::setprecision(1) << stats_.completion_rate()
              << " %    ║\n"
              << "╚══════════════════════════════════════════════╝\n";

    // Per arm statistics
    for (const auto& arm : arms_) {
        arm.print_stats(stats_.actual_duration);
    }

    // Fault report
    monitor_.print_report();
}

} // namespace sim
