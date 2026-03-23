#include "arm.h"
#include <algorithm>
#include <iostream>
#include <iomanip>

namespace sim {

Arm::Arm(ArmConfig cfg) : config_(std::move(cfg)) , last_state_change_(Clock::now()) {}

bool Arm::accepts(OperationType type) const {
    // quick membership check on accepted types
    return std::find(
        config_.accepted_types.begin(),
        config_.accepted_types.end(),
        type
    ) != config_.accepted_types.end();
}

bool Arm::enqueue(OperationControlBlock op) {
    // reject while faulted
    if (status_ == ArmStatus::FAULTED) return false;

    // reject if queue is full
    if (static_cast<int>(queue_.size()) >= config_.queue_capacity) return false;

    // reject unsupported type
    if (!accepts(op.config.type)) return false;

    queue_.push_back(std::move(op));
    return true;
}

void Arm::tick(TimePoint now) {
    // when faulted we do nothing until reset
    if (status_ == ArmStatus::FAULTED) return;

    // 1 check timeout for running op
    if (active_op_.has_value()) {
        check_timeout(now);
    }

    // 2 finish running op when completion time is reached
    if (active_op_.has_value()) {
        auto& op = active_op_.value();
        if (op.status == OperationStatus::RUNNING && now >= op.completion_time) {
            complete_current(now);
        }
    }

    // 3 if idle pick next op from queue
    if (!active_op_.has_value() && !queue_.empty()) {
        auto* next = select_next();
        if (next) {
            dispatch(*next, now);
            // remove selected op from queue after dispatch
            queue_.erase(
                std::remove_if(queue_.begin(), queue_.end(),
                    [&](const OperationControlBlock& q) {
                        return q.config.id == next->config.id;
                    }),
                queue_.end()
            );
        }
    }

    // 4 idle bookkeeping placeholder
    if (!active_op_.has_value() && status_ == ArmStatus::IDLE) {
        // currently utilization is computed from busy time only
    }
}

OperationControlBlock* Arm::select_next() {
    if (queue_.empty()) return nullptr;

    // first pass marks overdue queued ops
    TimePoint now = Clock::now();
    for (auto& op : queue_) {
        if (op.is_overdue(now)) {
            op.status = OperationStatus::TIMED_OUT;
            stats_.timeout_ops++;
            stats_.total_ops++;
            if (fault_cb_) {
                fault_cb_({
                    config_.id, op.config.id, op.config.name,
                    FaultType::TIMEOUT,
                    Microseconds(0),
                    now
                });
            }
        }
    }
    // remove timed out ops from queue
    queue_.erase(
        std::remove_if(queue_.begin(), queue_.end(),
            [](const OperationControlBlock& op) {
                return op.status == OperationStatus::TIMED_OUT;
            }),
        queue_.end()
    );

    if (queue_.empty()) return nullptr;

    if (policy_ == SchedulingPolicy::EDF) {
        // EDF pick nearest deadline
        return &(*std::min_element(queue_.begin(), queue_.end(),
            [](const OperationControlBlock& a, const OperationControlBlock& b) {
                return a.edf_key() < b.edf_key();
            }));
    } else if (policy_ == SchedulingPolicy::PRIORITY_BASED) {
        // priority scheduling
        return &(*std::max_element(queue_.begin(), queue_.end(),
            [](const OperationControlBlock& a, const OperationControlBlock& b) {
                return a.config.priority < b.config.priority;
            }));
    } else {
        // FIFO oldest first
        return &queue_.front();
    }
}

void Arm::dispatch(OperationControlBlock& op, TimePoint now) {
    op.status     = OperationStatus::RUNNING;
    op.start_time = now;

    // expected finish time
    op.completion_time = now + op.config.exec_time;

    // queue wait metric
    op.stats.queue_wait = std::chrono::duration_cast<Microseconds>(
        now - op.enqueue_time
    );

    status_ = ArmStatus::BUSY;

    // handler execution is simulated here
    if (op.config.handler) {
        op.config.handler();
    }

    active_op_ = op;
    stats_.total_ops++;
}

void Arm::check_timeout(TimePoint now) {
    if (!active_op_.has_value()) return;
    auto& op = active_op_.value();

    if (op.is_overdue(now) && op.status == OperationStatus::RUNNING) {
        op.status = OperationStatus::TIMED_OUT;
        stats_.timeout_ops++;

        auto overrun = std::chrono::duration_cast<Microseconds>(
            now - op.abs_deadline
        );

        if (fault_cb_) {
            fault_cb_({
                config_.id, op.config.id, op.config.name,
                FaultType::TIMEOUT,
                overrun,
                now
            });
        }

        // monitor decides how strict to be with repeated timeouts
        active_op_.reset();
        status_ = ArmStatus::IDLE;
    }
}

void Arm::complete_current(TimePoint now) {
    if (!active_op_.has_value()) return;
    auto& op = active_op_.value();

    op.status          = OperationStatus::COMPLETED;
    op.completion_time = now;

    // update per operation stats
    op.stats.actual_exec = std::chrono::duration_cast<Microseconds>(
        op.completion_time - op.start_time
    );
    op.stats.deadline_slack = op.time_remaining(now);
    op.stats.attempts++;

    stats_.completed_ops++;
    stats_.total_busy += op.stats.actual_exec;

    active_op_.reset();
    status_ = ArmStatus::IDLE;
    completed_ops_internal_.push_back(op);
}

std::vector<OperationControlBlock> Arm::collect_completed() {
    auto result = std::move(completed_ops_internal_);
    completed_ops_internal_.clear();
    return result;
}

void Arm::set_fault_callback(FaultCallback cb) {
    fault_cb_ = std::move(cb);
}

void Arm::set_policy(SchedulingPolicy policy) {
    policy_ = policy;
}

void Arm::reset_fault() {
    if (status_ == ArmStatus::FAULTED) {
        status_ = ArmStatus::IDLE;
        active_op_.reset();
    }
}

std::optional<OperationControlBlock> Arm::current_op() const {
    return active_op_;
}

int Arm::queue_size() const {
    return static_cast<int>(queue_.size());
}

void Arm::print_stats(Microseconds total_sim_time) const {
    std::cout << "\n+--------------------------------------------------+\n"
              << "|  Arm: " << std::left << std::setw(42) << config_.name << "|\n"
              << "|  Status: " << std::setw(39) << to_string(status_) << "|\n"
              << "+--------------------------------------------------+\n"
              << "| Total Operations : " << std::setw(29) << stats_.total_ops     << "|\n"
              << "| Completed        : " << std::setw(29) << stats_.completed_ops << "|\n"
              << "| Failed           : " << std::setw(29) << stats_.failed_ops    << "|\n"
              << "| Timeouts         : " << std::setw(29) << stats_.timeout_ops   << "|\n"
              << "| Utilization      : " << std::setw(27)
              << std::fixed << std::setprecision(1)
              << stats_.utilization(total_sim_time) << " %" << "|\n"
              << "+--------------------------------------------------+\n";
}

} // namespace sim
