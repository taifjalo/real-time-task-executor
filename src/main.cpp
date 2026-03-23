#include "executor.h"
#include <iostream>

using namespace sim;

static OperationControlBlock make_op(
    OperationId id, const std::string& name,
    OperationType type, int priority,
    Microseconds exec_time, Microseconds deadline,
    std::vector<OperationId> deps = {}
) {
    OperationControlBlock ocb;
    ocb.config.id           = id;
    ocb.config.name         = name;
    ocb.config.type         = type;
    ocb.config.priority     = priority;
    ocb.config.exec_time    = exec_time;
    ocb.config.deadline     = deadline;
    ocb.config.dependencies = std::move(deps);
    ocb.config.max_retries  = 1;
    ocb.config.handler      = [exec_time]() {
        auto end = Clock::now() + exec_time;
        while (Clock::now() < end) {}
    };
    auto now         = Clock::now();
    ocb.enqueue_time = now;
    ocb.abs_deadline = now + deadline;
    return ocb;
}

static void scenario_normal() {
    std::cout << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
    std::cout << "  SCENARIO 1: Normal Operation — Priority\n";
    std::cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";

    Executor exec(ExecutorConfig{
        .name = "Assembly Line Scenario 1",
        .policy = SchedulingPolicy::PRIORITY_BASED,
        .tick_interval = Microseconds(500),
        .sim_duration  = Microseconds(300'000),
        .fault_threshold = 3,
        .verbose = true
    });

    exec.add_arm(ArmConfig{.id=1,.name="Welding-Arm-A",
        .accepted_types={OperationType::WELD,OperationType::COOLDOWN},.queue_capacity=15});
    exec.add_arm(ArmConfig{.id=2,.name="Assembly-Arm-B",
        .accepted_types={OperationType::ASSEMBLE},.queue_capacity=15});
    exec.add_arm(ArmConfig{.id=3,.name="Inspection-Arm-C",
        .accepted_types={OperationType::INSPECT},.queue_capacity=15});

    // Product 1
    auto w1=make_op(1,"WELD_A1",   OperationType::WELD,    3,Microseconds(10'000),Microseconds(20'000));
    auto c1=make_op(2,"COOL_A1",   OperationType::COOLDOWN,2,Microseconds(5'000), Microseconds(40'000),{1});
    auto a1=make_op(3,"ASSEM_B1",  OperationType::ASSEMBLE,2,Microseconds(8'000), Microseconds(60'000),{1,2});
    auto i1=make_op(4,"INSP_C1",   OperationType::INSPECT, 1,Microseconds(3'000), Microseconds(80'000),{3});
    // Product 2 (parallel)
    auto w2=make_op(5,"WELD_A2",   OperationType::WELD,    3,Microseconds(12'000),Microseconds(25'000));
    auto c2=make_op(6,"COOL_A2",   OperationType::COOLDOWN,2,Microseconds(5'000), Microseconds(45'000),{5});
    auto a2=make_op(7,"ASSEM_B2",  OperationType::ASSEMBLE,2,Microseconds(9'000), Microseconds(70'000),{5,6});
    auto i2=make_op(8,"INSP_C2",   OperationType::INSPECT, 1,Microseconds(3'000), Microseconds(90'000),{7});

    exec.submit_batch({w1,w2,c1,c2,a1,a2,i1,i2});
    exec.run();
    exec.print_full_report();
}

static void scenario_stress_edf() {
    std::cout << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
    std::cout << "  SCENARIO 2: Stress Test — EDF Scheduling\n";
    std::cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";

    Executor exec(ExecutorConfig{
        .name="Assembly Line Scenario 2 EDF",
        .policy=SchedulingPolicy::EDF,
        .tick_interval=Microseconds(500),
        .sim_duration=Microseconds(400'000),
        .fault_threshold=4,
        .verbose=true
    });

    exec.add_arm(ArmConfig{.id=1,.name="Welding-Arm-A",
        .accepted_types={OperationType::WELD,OperationType::COOLDOWN},.queue_capacity=20});
    exec.add_arm(ArmConfig{.id=2,.name="Assembly-Arm-B",
        .accepted_types={OperationType::ASSEMBLE},.queue_capacity=20});
    exec.add_arm(ArmConfig{.id=3,.name="Inspection-Arm-C",
        .accepted_types={OperationType::INSPECT},.queue_capacity=20});

    std::vector<OperationControlBlock> ops;
    for (int p=0;p<3;p++) {
        OperationId b=static_cast<OperationId>(p*4+10);
        std::string ps=std::to_string(p);
        ops.push_back(make_op(b+0,"WELD_P" +ps,OperationType::WELD,    3,Microseconds(10'000),Microseconds(18'000)));
        ops.push_back(make_op(b+1,"COOL_P" +ps,OperationType::COOLDOWN,2,Microseconds(4'000), Microseconds(28'000),{b+0}));
        ops.push_back(make_op(b+2,"ASSEM_P"+ps,OperationType::ASSEMBLE,2,Microseconds(8'000), Microseconds(45'000),{b+0,b+1}));
        ops.push_back(make_op(b+3,"INSP_P" +ps,OperationType::INSPECT, 1,Microseconds(3'000), Microseconds(55'000),{b+2}));
    }
    exec.submit_batch(ops);
    exec.run();
    exec.print_full_report();
}

static void scenario_fault_recovery() {
    std::cout << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
    std::cout << "  SCENARIO 3: Fault Detection & Monitoring\n";
    std::cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";

    Executor exec(ExecutorConfig{
        .name="Assembly Line Scenario 3 Faults",
        .policy=SchedulingPolicy::PRIORITY_BASED,
        .tick_interval=Microseconds(500),
        .sim_duration=Microseconds(300'000),
        .fault_threshold=3,
        .verbose=true
    });

    exec.add_arm(ArmConfig{.id=1,.name="Welding-Arm-A",
        .accepted_types={OperationType::WELD,OperationType::COOLDOWN},.queue_capacity=10});
    exec.add_arm(ArmConfig{.id=2,.name="Assembly-Arm-B",
        .accepted_types={OperationType::ASSEMBLE},.queue_capacity=10});

    exec.submit(make_op(20,"WELD_OK1",  OperationType::WELD,    3,Microseconds(8'000), Microseconds(20'000)));
    exec.submit(make_op(21,"WELD_OK2",  OperationType::WELD,    3,Microseconds(9'000), Microseconds(25'000)));
    exec.submit(make_op(22,"WELD_BAD1", OperationType::WELD,    3,Microseconds(15'000),Microseconds(5'000)));
    exec.submit(make_op(23,"WELD_BAD2", OperationType::WELD,    3,Microseconds(15'000),Microseconds(5'000)));
    exec.submit(make_op(24,"WELD_BAD3", OperationType::WELD,    3,Microseconds(15'000),Microseconds(5'000)));
    exec.submit(make_op(25,"ASSEM_1",   OperationType::ASSEMBLE,2,Microseconds(6'000), Microseconds(60'000),{20}));

    exec.run();
    exec.print_full_report();
}

int main() {
    std::cout << "\n";
    std::cout << "╔══════════════════════════════════════════════════╗\n";
    std::cout << "║   Real-Time Task Executor v1.0                  ║\n";
    std::cout << "║   Industrial Automation Simulation              ║\n";
    std::cout << "╚══════════════════════════════════════════════════╝\n";

    scenario_normal();
    scenario_stress_edf();
    scenario_fault_recovery();

    std::cout << "\nAll scenarios complete.\n\n";
    return 0;
}
