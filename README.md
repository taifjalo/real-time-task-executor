# Real-Time Task Executor

A small simulation of a multi-arm industrial automation cell that demonstrates priority scheduling, deadline enforcement, dependency management, fault detection/response, and execution profiling for time-critical operations.

## Quick links

- Project vision and goals: `docs/Project_Vision_and_Goals.md`

## Building

Requires CMake 3.16 or newer and a C++17 compiler.

```bash
cmake -S . -B build
cmake --build build
./build/rtte            # run the simulation
./build/test_executor   # run the unit tests
```

## Where to look next

- `src/` — core implementation (`executor.cpp`, `arm.cpp`, `fault_monitor.cpp`)
- `include/` — public headers and data models
- `tests/` — unit tests
- `docs/` — planning artifacts and onboarding

## Known limitations

- Timing model is software simulated, not hardware clock driven. The busy wait loop keeps scheduling deterministic in this demo, but CPU usage is high and wall clock behavior is not representative of a real embedded target.
- Arm assignment uses a simple least queue size heuristic. It works for small examples but can lead to imbalance when task types and deadlines are mixed heavily.
- Fault handling is mostly detect and report. The monitor logs faults and can halt an arm at threshold, but does not yet implement retry backoff, task migration strategy, or graceful degradation policies.
- State is in memory only. There is no persistent event log or checkpointing, so a crash loses run history and partial progress.
- Test coverage is still basic. Current tests validate core behavior, but edge cases around dependency chains, timeout races, and long stress runs need broader automated coverage.

## Planned improvements

- Replace busy wait with configurable sleep plus jitter measurement mode.
- Add pluggable arm selection policies and compare them with metrics.
- Extend fault monitor with configurable recovery actions.
- Add structured run log export for post run analysis.
- Expand unit and scenario tests for failure heavy cases.
