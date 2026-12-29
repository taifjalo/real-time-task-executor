//  test_executor.cpp
#include "executor.h"
#include <iostream>
#include <stdexcept>
#include <cassert>

using namespace sim;

// Harness 
static int total = 0, passed = 0, failed = 0;

#define TEST(name) static void name()
#define RUN(name)  do { \
    ++total; \
    try { name(); ++passed; \
        std::cout << "  \033[32m[PASS]\033[0m " #name "\n"; } \
    catch (const std::exception& e) { ++failed; \
        std::cout << "  \033[31m[FAIL]\033[0m " #name " — " << e.what() << "\n"; } \
} while(0)

#define ASSERT_TRUE(c)   do { if(!(c))    throw std::runtime_error("ASSERT_TRUE failed: " #c); } while(0)
#define ASSERT_FALSE(c)  do { if(c)       throw std::runtime_error("ASSERT_FALSE failed: " #c); } while(0)
#define ASSERT_EQ(a,b)   do { if((a)!=(b)) throw std::runtime_error("ASSERT_EQ failed: " #a " != " #b); } while(0)
#define ASSERT_GE(a,b)   do { if((a)<(b)) throw std::runtime_error("ASSERT_GE failed: " #a " < " #b); } while(0)
#define ASSERT_GT(a,b)   do { if((a)<=(b)) throw std::runtime_error("ASSERT_GT failed: " #a " <= " #b); } while(0)

// Helper Functions 
static OperationControlBlock quick_op(
    OperationId id, OperationType type,
    Microseconds exec_time, Microseconds deadline,
    std::vector<OperationId> deps = {},
    int priority = 1
) {
    OperationControlBlock ocb;
    ocb.config.id           = id;
    ocb.config.name         = "op_" + std::to_string(id);
    ocb.config.type         = type;
    ocb.config.priority     = priority;
    ocb.config.exec_time    = exec_time;
    ocb.config.deadline     = deadline;
    ocb.config.dependencies = std::move(deps);
    ocb.config.handler      = [exec_time](){
        auto end = Clock::now() + exec_time;
        while (Clock::now() < end) {}
    };
    auto now         = Clock::now();
    ocb.enqueue_time = now;
    ocb.abs_deadline = now + deadline;
    return ocb;
}

static Executor make_executor(
    SchedulingPolicy p = SchedulingPolicy::PRIORITY_BASED,
    bool verbose = false,
    Microseconds dur = Microseconds(200'000)
) {
    Executor exec(ExecutorConfig{
        .policy = p,
        .tick_interval = Microseconds(500),
        .sim_duration  = dur,
        .fault_threshold = 3,
        .verbose = verbose
    });
    exec.add_arm(ArmConfig{
        .id=1,
        .name="Arm-Weld",
        .accepted_types={OperationType::WELD,OperationType::COOLDOWN},
        .queue_capacity=20});
    exec.add_arm(ArmConfig{
        .id=2,
        .name="Arm-Asm",
        .accepted_types={OperationType::ASSEMBLE},
        .queue_capacity=20});
    exec.add_arm(ArmConfig{
        .id=3,
        .name="Arm-Insp",
        .accepted_types={OperationType::INSPECT},
        .queue_capacity=20});
    return exec;
}

//  Tests Arm
TEST(arm_accepts_correct_types) {
    Arm arm(ArmConfig{
        .id=1,.name="TestArm",
        .accepted_types={OperationType::WELD},.queue_capacity=5
    });
    ASSERT_TRUE(arm.accepts(OperationType::WELD));
    ASSERT_FALSE(arm.accepts(OperationType::ASSEMBLE));
    ASSERT_FALSE(arm.accepts(OperationType::INSPECT));
}

TEST(arm_rejects_when_faulted) {
    Arm arm(ArmConfig{
        .id=1,.name="FaultedArm",
        .accepted_types={OperationType::WELD},.queue_capacity=5
    });
    auto op = quick_op(1, OperationType::WELD, Microseconds(1'000), Microseconds(50'000));

    arm.halt();
    ASSERT_TRUE(arm.is_faulted());
    ASSERT_FALSE(arm.enqueue(op));

    arm.reset_fault();
    ASSERT_FALSE(arm.is_faulted());
    ASSERT_TRUE(arm.enqueue(op));
}

TEST(arm_queue_capacity_enforced) {
    Arm arm(ArmConfig{
        .id=1,
        .name="SmallArm",
        .accepted_types={OperationType::WELD},
        .queue_capacity=2
    });
    auto op1 = quick_op(1, OperationType::WELD, Microseconds(5'000), Microseconds(50'000));
    auto op2 = quick_op(2, OperationType::WELD, Microseconds(5'000), Microseconds(50'000));
    auto op3 = quick_op(3, OperationType::WELD, Microseconds(5'000), Microseconds(50'000));

    ASSERT_TRUE(arm.enqueue(op1));
    ASSERT_TRUE(arm.enqueue(op2));
    ASSERT_FALSE(arm.enqueue(op3)); 
}

TEST(arm_executes_operation) {
    Arm arm(ArmConfig{
        .id=1,
        .name="ExecArm",
        .accepted_types={OperationType::WELD},
        .queue_capacity=5
    });
    bool ran = false;
    OperationControlBlock op = quick_op(1,OperationType::WELD,Microseconds(2'000),Microseconds(50'000));
    op.config.handler = [&ran](){ ran = true; };
    arm.enqueue(op);

    
    arm.tick(Clock::now());
    ASSERT_TRUE(ran);
}

TEST(arm_idle_after_completion) {
    Arm arm(ArmConfig{
        .id=1,
        .name="IdleArm",
        .accepted_types={OperationType::INSPECT},.queue_capacity=5
    });
    auto op = quick_op(1,OperationType::INSPECT,Microseconds(1'000),Microseconds(50'000));
    arm.enqueue(op);
    arm.tick(Clock::now());

    
    auto end = Clock::now() + Microseconds(5'000);
    while(Clock::now() < end) {}

    arm.tick(Clock::now());
    ASSERT_TRUE(arm.is_idle());
}

//  Tests Operation
TEST(operation_deadline_check) {
    auto op = quick_op(1,OperationType::WELD,Microseconds(5'000),Microseconds(10'000));
    auto now = Clock::now();
    ASSERT_FALSE(op.is_overdue(now));
    auto future = now + Microseconds(20'000);
    ASSERT_TRUE(op.is_overdue(future));
}

TEST(operation_time_remaining_positive) {
    auto op  = quick_op(1,OperationType::WELD,Microseconds(5'000),Microseconds(100'000));
    auto now = Clock::now();
    auto rem = op.time_remaining(now);
    ASSERT_GT(rem.count(), 0LL);
}

TEST(operation_edf_key_ordering) {
    auto now  = Clock::now();
    auto op_a = quick_op(1,OperationType::WELD,Microseconds(5'000),Microseconds(10'000));
    auto op_b = quick_op(2,OperationType::WELD,Microseconds(5'000),Microseconds(50'000));
    // op_a عندها deadline أقرب → edf_key أصغر
    ASSERT_TRUE(op_a.edf_key() < op_b.edf_key());
}

TEST(operation_is_terminal_states) {
    auto op = quick_op(1,OperationType::WELD,Microseconds(1'000),Microseconds(10'000));
    ASSERT_FALSE(op.is_terminal()); // PENDING ليس terminal
    op.status = OperationStatus::COMPLETED;
    ASSERT_TRUE(op.is_terminal());
    op.status = OperationStatus::FAILED;
    ASSERT_TRUE(op.is_terminal());
    op.status = OperationStatus::TIMED_OUT;
    ASSERT_TRUE(op.is_terminal());
}

TEST(operation_can_retry_logic) {
    auto op = quick_op(1,OperationType::WELD,Microseconds(1'000),Microseconds(10'000));
    op.config.max_retries = 2;
    op.status = OperationStatus::FAILED;
    op.retry_count = 0;
    ASSERT_TRUE(op.can_retry());
    op.retry_count = 2;
    ASSERT_FALSE(op.can_retry()); 
}

// Tests Executor
TEST(executor_submits_and_runs_single_op) {
    auto exec = make_executor();
    auto op = quick_op(1, OperationType::WELD, Microseconds(5'000), Microseconds(50'000));
    ASSERT_TRUE(exec.submit(op));
    exec.run();
    ASSERT_GE(exec.stats().total_ops_completed, 1ULL);
}

TEST(executor_rejects_unknown_type_op) {
    Executor exec(ExecutorConfig{
        .tick_interval=Microseconds(500),
        .sim_duration=Microseconds(50'000),
        .verbose=false
    });
    exec.add_arm(ArmConfig{
        .id=1,.name="WeldOnly",
        .accepted_types={OperationType::WELD},.queue_capacity=5
    });
    auto op = quick_op(1,OperationType::INSPECT,Microseconds(1'000),Microseconds(20'000));
    bool accepted = exec.submit(op);
    ASSERT_FALSE(accepted);
    ASSERT_EQ(exec.stats().total_ops_dropped, 1ULL);
}

TEST(executor_dependency_blocks_until_met) {
    auto exec = make_executor(SchedulingPolicy::PRIORITY_BASED, false, Microseconds(300'000));

    auto w = quick_op(1, OperationType::WELD,    Microseconds(5'000), Microseconds(50'000));
    auto a = quick_op(2, OperationType::ASSEMBLE, Microseconds(5'000), Microseconds(100'000), {1});

    exec.submit(w);
    exec.submit(a);
    ASSERT_EQ(exec.stats().total_ops_completed, 0ULL);  // nothing runs before run()

    exec.run();
    ASSERT_EQ(exec.stats().total_ops_completed, 2ULL);
}

TEST(executor_all_complete_scenario_1) {
    auto exec = make_executor(SchedulingPolicy::PRIORITY_BASED, false, Microseconds(300'000));

    auto w1=quick_op(1,OperationType::WELD,    Microseconds(8'000), Microseconds(20'000),{},3);
    auto c1=quick_op(2,OperationType::COOLDOWN, Microseconds(4'000), Microseconds(35'000),{1},2);
    auto a1=quick_op(3,OperationType::ASSEMBLE, Microseconds(7'000), Microseconds(55'000),{1,2},2);
    auto i1=quick_op(4,OperationType::INSPECT,  Microseconds(3'000), Microseconds(70'000),{3},1);

    exec.submit_batch({w1,c1,a1,i1});
    exec.run();

    ASSERT_EQ(exec.stats().total_ops_submitted, 4ULL);
    ASSERT_EQ(exec.stats().total_ops_completed, 4ULL);
    ASSERT_EQ(exec.stats().total_ops_failed,    0ULL);
}

TEST(executor_fault_monitor_counts_timeouts) {
    Executor exec(ExecutorConfig{
        .tick_interval=Microseconds(500),
        .sim_duration=Microseconds(200'000),
        .fault_threshold=5,
        .verbose=false
    });
    exec.add_arm(ArmConfig{.id=1,.name="Arm",
        .accepted_types={OperationType::WELD},.queue_capacity=10});

    for (int i=1;i<=3;i++) {
        exec.submit(quick_op(i,OperationType::WELD,
            Microseconds(20'000), Microseconds(3'000)));
    }
    exec.run();
    ASSERT_GE(exec.monitor().stats().total_faults, 1ULL);
}

TEST(executor_halts_arm_at_fault_threshold) {
    Executor exec(ExecutorConfig{
        .tick_interval=Microseconds(500),
        .sim_duration=Microseconds(60'000),
        .fault_threshold=1,
        .verbose=false
    });
    exec.add_arm(ArmConfig{.id=1,.name="Arm",
        .accepted_types={OperationType::WELD},.queue_capacity=10});

    exec.submit(quick_op(1,OperationType::WELD,Microseconds(5'000),Microseconds(2'000), {},2));
    exec.submit(quick_op(2,OperationType::WELD,Microseconds(1'000),Microseconds(50'000),{},1));
    exec.run();

    ASSERT_TRUE(exec.arms().front().is_faulted());
    ASSERT_EQ(exec.stats().total_ops_completed, 0ULL);  // nothing runs after the halt
    ASSERT_EQ(exec.stats().total_ops_timeout,   1ULL);
    ASSERT_EQ(exec.stats().total_ops_not_run,   1ULL);
}

TEST(executor_report_matches_fault_history) {
    auto exec = make_executor(SchedulingPolicy::EDF,false,Microseconds(100'000));
    exec.submit(quick_op(1,OperationType::WELD,    Microseconds(5'000),Microseconds(2'000)));      // times out while running
    exec.submit(quick_op(2,OperationType::WELD,    Microseconds(1'000),Microseconds(3'000)));      // times out in the queue
    exec.submit(quick_op(3,OperationType::WELD,    Microseconds(1'000),Microseconds(60'000)));     // completes
    exec.submit(quick_op(4,OperationType::ASSEMBLE,Microseconds(1'000),Microseconds(60'000),{1})); // blocked for good
    exec.run();

    const auto& s = exec.stats();
    ASSERT_EQ(s.total_ops_timeout,   exec.monitor().stats().timeouts);
    ASSERT_EQ(s.total_ops_timeout,   2ULL);
    ASSERT_EQ(s.total_ops_completed, 1ULL);
    ASSERT_EQ(s.total_ops_not_run,   1ULL);
    ASSERT_EQ(s.total_ops_submitted, s.total_ops_completed + s.total_ops_failed
        + s.total_ops_timeout + s.total_ops_dropped + s.total_ops_not_run);
}

TEST(executor_completion_rate_100_easy_ops) {
    auto exec = make_executor(SchedulingPolicy::PRIORITY_BASED,false,Microseconds(400'000));

    exec.submit(quick_op(1,OperationType::WELD,    Microseconds(3'000),Microseconds(100'000),{},3));
    exec.submit(quick_op(2,OperationType::ASSEMBLE, Microseconds(3'000),Microseconds(150'000),{1},2));
    exec.submit(quick_op(3,OperationType::INSPECT,  Microseconds(2'000),Microseconds(200'000),{2},1));

    exec.run();
    ASSERT_EQ(exec.stats().total_ops_completed, 3ULL);
    double rate = exec.stats().completion_rate();
    ASSERT_TRUE(rate > 99.0);
}

TEST(executor_edf_vs_priority_same_ops) {
    auto run_with_policy = [](SchedulingPolicy p) -> uint64_t {
        auto exec = make_executor(p, false, Microseconds(300'000));
        exec.submit(quick_op(1,OperationType::WELD,    Microseconds(8'000),Microseconds(30'000),{},3));
        exec.submit(quick_op(2,OperationType::COOLDOWN, Microseconds(4'000),Microseconds(50'000),{1},2));
        exec.submit(quick_op(3,OperationType::ASSEMBLE, Microseconds(7'000),Microseconds(70'000),{1,2},2));
        exec.run();
        return exec.stats().total_ops_completed;
    };

    auto pri_completed = run_with_policy(SchedulingPolicy::PRIORITY_BASED);
    auto edf_completed = run_with_policy(SchedulingPolicy::EDF);

    ASSERT_EQ(pri_completed, 3ULL);
    ASSERT_EQ(edf_completed, 3ULL);
}

//  Tests FaultMonitor
TEST(fault_monitor_counts_correctly) {
    FaultMonitor mon(10);
    std::vector<Arm> arms;

    FaultEvent e1{1, 1, "OP_1", FaultType::TIMEOUT,    Microseconds(100), Clock::now()};
    FaultEvent e2{1, 2, "OP_2", FaultType::OVERLOAD,   Microseconds(0),   Clock::now()};
    FaultEvent e3{2, 3, "OP_3", FaultType::SEQUENCE_ERROR, Microseconds(0), Clock::now()};

    mon.on_fault(e1, arms);
    mon.on_fault(e2, arms);
    mon.on_fault(e3, arms);

    ASSERT_EQ(mon.stats().total_faults,    3ULL);
    ASSERT_EQ(mon.stats().timeouts,        1ULL);
    ASSERT_EQ(mon.stats().overloads,       1ULL);
    ASSERT_EQ(mon.stats().sequence_errors, 1ULL);
}

//  Tests main
int main() {
    std::cout << "\n╔════════════════════════════╗\n";
    std::cout << "║   RTTE Unit Tests            ║\n";
    std::cout << "╚══════════════════════════════╝\n\n";

    std::cout << "── Arm Tests ──\n";
    RUN(arm_accepts_correct_types);
    RUN(arm_rejects_when_faulted);
    RUN(arm_queue_capacity_enforced);
    RUN(arm_executes_operation);
    RUN(arm_idle_after_completion);

    std::cout << "\n── Operation Tests ──\n";
    RUN(operation_deadline_check);
    RUN(operation_time_remaining_positive);
    RUN(operation_edf_key_ordering);
    RUN(operation_is_terminal_states);
    RUN(operation_can_retry_logic);

    std::cout << "\n── Executor Tests ──\n";
    RUN(executor_submits_and_runs_single_op);
    RUN(executor_rejects_unknown_type_op);
    RUN(executor_dependency_blocks_until_met);
    RUN(executor_all_complete_scenario_1);
    RUN(executor_fault_monitor_counts_timeouts);
    RUN(executor_halts_arm_at_fault_threshold);
    RUN(executor_report_matches_fault_history);
    RUN(executor_completion_rate_100_easy_ops);
    RUN(executor_edf_vs_priority_same_ops);

    std::cout << "\n── FaultMonitor Tests ──\n";
    RUN(fault_monitor_counts_correctly);

    std::cout << "\n╔═══════════════════════════════════════════╗\n";
    std::cout << "║  Results: " << passed << "/" << total << " passed";
    if (failed > 0)
        std::cout << "   (" << failed << " FAILED)";
    std::cout << "\n╚═══════════════════════════════════════════╝\n\n";

    return (failed == 0) ? 0 : 1;
}
