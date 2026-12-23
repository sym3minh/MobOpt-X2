# MobOpt-X2

**Hệ thống Mô phỏng Di động Đa-UE & Tự tối ưu Chuyển giao (Mobility Robustness Optimization — MRO)** xây dựng bằng C/C++ trên Linux (WSL2), sử dụng kiến trúc đa tiến trình, Linux Kernel SCTP (`IPPROTO_SCTP`), POSIX Shared Memory lock-free và trực quan hóa trên Google Maps.

> **Trạng thái hiện tại:** **Phase 0 — Tài liệu nền tảng & Kiến trúc** (chưa viết mã nguồn và chưa lập implementation plan chi tiết).

---

## Tổng quan Kiến trúc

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

## Tài liệu Dự án (`docs/`)

Toàn bộ tài liệu được thu gọn thành **4 file cốt lõi**, đọc theo thứ tự từ trên xuống dưới:

| Thứ tự | Tài liệu | Nội dung chính |
| :--- | :--- | :--- |
| 1 | [`00-project-brief.md`](docs/00-project-brief.md) | Đề bài MRO, triết lý *Learning-First*, hồ sơ người học (nối từ OOP sang RAII/C++17 & C11, Linux) và bản đồ đọc 9 cuốn sách trong `docs/references/`. |
| 2 | [`01-environment.md`](docs/01-environment.md) | Cấu hình máy thực tế, hướng dẫn dùng **Cách 2 (`~/projects/MobOpt-X2` trong WSL2)** cho người mới Linux, lưu ý WSL2 và chuẩn biên dịch/debug/profiling. |
| 3 | [`02-domain-and-architecture.md`](docs/02-domain-and-architecture.md) | Toàn bộ kiến thức Viễn thông (Event A3, X2 HO, RLF, MRO), kiến trúc đa tiến trình, tách lớp C/C++17, POSIX SHM (`SeqLock` + `SPSC Ring`) và SCTP. |
| 4 | [`03-scope-and-roadmap.md`](docs/03-scope-and-roadmap.md) | Phạm vi MVP vs Non-Goals, ngân sách quy mô trên máy hiện tại và lộ trình 6 mốc học tập **M0–M6** (8–12 tuần). |
| — | [`PROGRESS.md`](PROGRESS.md) | Nhật ký tiến độ thực tế, quy ước làm việc và checklist các bước đang thực hiện. |
