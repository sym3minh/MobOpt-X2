# MobOpt-X2

**Multi-UE Mobility & Mobility Robustness Optimization (MRO) Simulator** built in C/C++17 on Linux (WSL2). The target architecture combines a deterministic pure-domain library with a multi-process RAN runtime communicating over Linux Kernel SCTP (`IPPROTO_SCTP`), lock-free POSIX Shared Memory, and a Google Maps telemetry visualizer.

> **Current Status:** **Milestone 1 (In Progress)** — Pure C++17 Domain Layer (`libmobopt_domain.a`).

---

## Architecture Overview

```mermaid
flowchart LR
    GEO["Offline Geo Fetcher\n(Google Routes + Elevation)"] -->|Local Cache| AIR["Air-Interface Simulator\n(air_sim: RSRP / SINR / Mobility)"]
    SUP["Process Supervisor\n(fork / exec / signalfd)"] -.->|Manages| AIR
    SUP -.->|Manages| ENB["RAN Node Processes\n(enb_node x N)"]
    SUP -.->|Manages| MRO["MRO Controller\n(mro_ctrl: Closed-Loop SON)"]
    AIR -->|"POSIX SHM (/dev/shm)\nSeqLock + SPSC Ring"| ENB
    ENB <-->|"X2-lite over Linux SCTP\n(Multi-Streaming)"| ENB
    ENB -->|"KPI / RLF / HO Reports"| MRO
    MRO -->|"CIO / TTT Updates"| ENB
    MRO -->|"Telemetry Stream"| WEB["Web Visualizer\n(Google Maps JS API)"]
```

---

## Implemented Domain Modules

All modules below live in `libmobopt_domain.a` (`include/mobopt/domain/`, `src/domain/`) with zero Linux syscalls and unit tests in `tests/domain/`:

- **`types`**: Core IDs, integer millisecond timestamps (`SimTimeMs`, `DurationMs`), RF/HO parameter structs, and power math helpers (`dbm_to_mw`, `mw_to_dbm`, Jacobian log-sum-exp `db_sum`).
- **`radio_channel`**: Log-distance path loss, terrain loss input, per-`(UE, Cell)` Gudmundson spatially correlated shadow fading (deterministic SplitMix64 seeding), and `db_sum`-based SINR.
- **`l3_filter`**: 3GPP TS 36.331 Layer 3 filtering in the linear power domain via `db_sum`, plus fixed-capacity `std::array` `L3FilterBank` (zero heap allocation).
- **`event_a3`**: 3GPP Event A3 entering/leaving predicates, hysteresis deadband, CIO (`Ocn`), and fixed-capacity edge-triggered `TTT` detector (`EventA3Detector`, zero heap allocation).

**Upcoming in Milestone 1:** `rlf_detector` (`Q_out`/`Q_in`, `N310`/`N311`, `T310`/`T311`), `ho_fsm` (event-driven Mealy FSM with `T304` and 4-class MRO failure attribution), and `scenario_runner`.

---

## Tech Stack

- **Current (M1):** C++17 (strict `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`), CMake, Ninja, GoogleTest, ASan/UBSan, `clang-format`, `clang-tidy`.
- **Planned (M2–M5):** C11 X2 binary wire shared library (`libmobopt_x2wire.so`), Linux `fork`/`exec`/`epoll`/`timerfd`/`signalfd`, Kernel SCTP multi-streaming, lock-free POSIX SHM (`SeqLock` + `SPSC Ring`), multithreading (`std::thread`), file-backed `mmap`, SQLite, and non-blocking TCP telemetry streaming.

---

## Build & Test (Ubuntu / WSL2)

```bash
# Configure with AddressSanitizer + UndefinedBehaviorSanitizer
cmake -G Ninja -B build/asan -DCMAKE_BUILD_TYPE=Debug -DMOBOPT_SANITIZER=asan

# Build library and unit tests
cmake --build build/asan

# Run unit tests (21/21 passing)
ctest --test-dir build/asan --output-on-failure
```

Optional formatting and static analysis checks:

```bash
clang-format --dry-run --Werror include/mobopt/domain/*.hpp src/domain/*.cpp tests/domain/*.cpp
clang-tidy -p build/asan src/domain/*.cpp tests/domain/*.cpp
```
