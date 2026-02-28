# Project Vision & Goals

**Project:** Real-Time Task Executor (simulation)
**Repository:** real-time-task-executor
**Maintainers / Team:**

## Project Vision

A real-time task execution engine that simulates a multi-arm industrial automation cell. The system demonstrates priority scheduling, deadline enforcement, dependency management, fault detection/response, and execution profiling for time-critical operations. The simulation is intended for studying scheduling strategies, fault handling policies, and system observability in time-constrained environments.

## Product Goal

Provide a small, extensible simulation framework that models task submission, arm specialization, scheduling policies (priority / EDF / FIFO), fault monitoring, and reporting. Enable repeatable experiments, clear metrics, and easy extension to test new scheduling and recovery strategies.

## Objectives

- Implement a central `Executor` that coordinates arms and dispatches operations.
- Implement `Arm` objects that accept limited operation types and manage their local queues.
- Provide a `FaultMonitor` to centralize fault detection and recovery decisions.
- Support operation `dependencies`, absolute `deadlines`, and `priorities`.
- Produce per-operation and per-arm statistics for analysis.
- Ship sample scenarios and unit tests to validate behavior.

## Selected Backlog Items

- Core components: `Executor`, `Arm`, `OperationControlBlock`, `FaultMonitor`
- Scheduling policies: Priority-based, Earliest-Deadline-First (EDF), FIFO
- Dependency management and pending-queue handling
- Fault handling policies and configurable thresholds
- Simulation scenarios (normal operation, overload, fault injection)
- Unit tests for scheduling, deadline detection, and fault handling
- Documentation and onboarding (this document)

## Planned Tasks / Breakdown (initial sprints)

### Sprint 1 — Foundation

- Define project scope and repo structure
- Add basic types and data models (`types.h`, `operation.h`)
- Implement `Executor` skeleton and simple submit/dispatch flow
- Add README and documentation placeholders

### Sprint 2 — Core Features

- Implement `Arm` queueing and `tick()` loop
- Implement scheduling policies and selection logic
- Implement `FaultMonitor` and fault event wiring
- Add basic scenarios and unit tests

### Sprint 3 — Validation & UX

- Add more scenarios (overload, chained dependencies, retries)
- Improve statistics collection and reporting
- Add CI for building and running tests
- Add contributor guide and onboarding docs

## Definition of Done

- Feature implemented and covered by unit tests where applicable
- Code builds cleanly on CI (CMake build) and tests pass
- Documentation updated (usage + design notes)
- Reviewed via pull request and merged into main branch

## Next Steps

1. Review the `docs/` folder and update team/contact details.
2. Run the existing simulation scenarios in `src/main.cpp` and capture outputs.
3. Add any missing unit tests for scheduling and faults.

---

_This document was created by adapting sprint planning artifacts and aligning them with the real-time task executor simulation._
