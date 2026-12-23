# 00 — Đề bài, Mục tiêu Học tập & Bản đồ Tài liệu

## 1. Đề bài & Triết lý "Learning-First"

Trong mạng di động 4G LTE / 5G NR, khi thuê bao (UE) di chuyển dọc các tuyến đường đô thị hoặc cao tốc, cấu hình tham số chuyển giao (`Hysteresis`, `Time-to-Trigger`, `Cell Individual Offset — CIO`) không chuẩn sẽ gây ra:
- **Ping-Pong Handover:** Thuê bao nhảy trạm liên tục trong thời gian ngắn, gây quá tải báo hiệu.
- **Too-Early / Too-Late / Wrong-Cell Handover:** Chuyển giao quá sớm hoặc quá trễ dẫn đến **rớt kết nối (RLF — Radio Link Failure)**.

**MobOpt-X2** mô phỏng hàng nghìn UE di chuyển trên quỹ đạo thực tế (lấy từ Google Routes & Elevation API lưu cục bộ), cho phép các tiến trình trạm phát sóng giao tiếp qua **Linux Kernel SCTP** và bộ nhớ chia sẻ **POSIX Shared Memory lock-free**, đồng thời cài đặt bộ điều khiển vòng kín **MRO** (chuẩn 3GPP TS 36.331 / TS 36.423 / TS 36.902) để tự động tối ưu `CIO`/`TTT` và trực quan hóa trước/sau tối ưu trên Google Maps.

### Triết lý thiết kế
- **Tự tay xây dựng cơ chế cốt lõi:** Tự cài đặt `epoll`, `timerfd`, `signalfd`, `fork`/`exec`, `shm_open` + `mmap` (`SeqLock`, `SPSC Ring Buffer`), socket `IPPROTO_SCTP` multi-stream và State Machine chuyển giao.
- **Dùng thư viện ngoài có chọn lọc ở lớp phụ trợ:** Chỉ dùng GoogleTest để kiểm thử, JSON/SQLite để lưu cache bản đồ & KPI, và một Web Gateway gọn nhẹ + Google Maps JS API để hiển thị.

---

## 2. Hồ sơ Xuất phát điểm & Lộ trình Bù đắp Kiến thức

### Xuất phát điểm hiện tại
- **Đã nắm:** C/C++ cơ bản (con trỏ, `struct`, OOP class/inheritance).
- **Cần học & thực hành xuyên suốt dự án:**
  1. **Cầu nối từ OOP sang Modern C++ (C++17) & C11 chuẩn:**
     - **RAII & Smart Pointers:** Thực chất là tận dụng chính *Constructor* và *Destructor* của OOP mà bạn đã biết để "bọc" tài nguyên (bộ nhớ `new`, file descriptor `int fd`, vùng `mmap`, `std::thread`). Khi biến ra khỏi scope, Destructor tự động `delete`, `close(fd)` hoặc `join()` — giúp không bao giờ quên giải phóng khi có lỗi hoặc `return` sớm. `std::unique_ptr` làm việc này tự động cho con trỏ.
     - Các công cụ **C++17** sẽ dùng dần: `enum class`, move semantics (`std::move` chuyển quyền sở hữu tài nguyên thay vì copy), `std::optional` / `std::variant` (xử lý lỗi & State Machine an toàn), `std::string_view`, structured bindings (`auto [a, b] = ...`), `if constexpr`, và `std::atomic` / `std::thread` / `std::mutex` / `std::condition_variable`.
     - **C11 thuần & biên giới C/C++ ABI:** Tự viết 1 module đóng gói bản tin nhị phân X2 bằng C11 (`extern "C"`) biên dịch dạng thư viện động `.so` để nắm vững pointer arithmetic, struct layout và dynamic linking.
  2. **Linux từ con số 0 đến System Programming:**
     - Đi từ thao tác terminal & hệ thống tệp cơ bản (M0) → tiến trình & file descriptor (`fork`, `epoll`, `timerfd`, `signalfd`) (M2) → bộ nhớ chia sẻ `shm_open`/`mmap` (M3) → quan sát kernel (`/proc/net/sctp`, `strace`, `sctp.ko`) và lab kernel module tùy chọn (M6).

### Tóm tắt 11 nhóm năng lực mục tiêu
1. **C11 & Modern C++ (C++17):** RAII, smart pointers, move semantics, `std::optional`, `std::variant`, `std::string_view`, structured bindings, kết hợp module C11 thuần (`extern "C"`) và xử lý `errno` POSIX sạch sẽ.
2. **Kiến trúc & Design Patterns:** Tách Domain Logic thuần khiết khỏi Linux OS Layer; áp dụng State Machine, Strategy/Policy, Reactor pattern.
3. **Memory & Performance Optimization:** Cache line (`64B`), `alignas(64)` chống false sharing, **SoA (Structure of Arrays)**, **Custom Fixed-size Memory Pool / Arena Allocator**, không cấp phát động trên hot path.
4. **Multithreading & Concurrency:** Đa luồng trong tiến trình (**Thread Pool với `std::thread`, `std::mutex`, `std::condition_variable`**) kết hợp C++17 Memory Model (`acquire`/`release`/`relaxed`), tự cài đặt & kiểm chứng `SeqLock` + `SPSC Ring Buffer` không data race.
5. **Linux System Programming:** `fork`, `execve`, `waitpid`, `signalfd`, `timerfd`, low-level File I/O (`open`/`read`/`write`/`fsync`), file-backed `mmap` và POSIX Shared Memory (`shm_open`, `ftruncate`, `shm_unlink`).
6. **Linux Networking & I/O Multiplexing:** Non-blocking `epoll` (Level & Edge Triggered), so sánh trực tiếp **TCP `SOCK_STREAM`** (partial read/write) với **Linux Kernel SCTP** (message boundaries, multi-streaming tránh Head-of-Line blocking).
7. **Kernel & Driver cơ bản:** Quan sát xuyên suốt user-space / kernel-space qua `/proc/<pid>/*`, `/proc/net/sctp/*`, `/sys/module/sctp/`, `sysctl`, `strace`, và lab nhỏ trên `WSL2-Linux-Kernel`.
8. **Biên dịch & Linking:** CMake + Ninja, compiler warnings khắt khe, phân biệt **Static (`.a`) và Shared Library (`.so`, `-fPIC`, `RPATH`)**, các profile build (`Debug`, `ASan+UBSan`, `TSan`, `RelWithDebInfo`), đọc ELF bằng `ldd`, `nm`, `readelf`, `objdump`.
9. **Debugging & Memory Safety:** GDB đa tiến trình (`detach-on-fork`), core dump, ASan, UBSan, TSan và Valgrind (`--track-fds=yes`).
10. **Profiling & Tracing:** Đo độ trễ `p50`/`p95`/`p99` bằng `CLOCK_MONOTONIC_RAW`, `strace -c`, `tcpdump`/`tshark` bắt gói SCTP, `perf` & FlameGraph.
11. **Testing & Quy trình + Google Maps:** GoogleTest (unit + integration + fault-injection), `clang-format`/`clang-tidy`, offline Routes/Elevation cache và trực quan hóa Maps JS API.

---

## 3. Bản đồ Đọc Sách "Just-in-Time" (`docs/references/`)

Trong `docs/references/` hiện có sẵn **9 cuốn sách PDF**. Thay vì đọc hết trước khi code, hãy áp dụng chiến lược **Just-in-Time**: chỉ đọc đúng 15–30 trang gắn với Milestone đang làm.

| Sách hiện có (`docs/references/`) | Chương trọng tâm cần đọc | Gắn với Milestone |
| :--- | :--- | :--- |
| **`C++/Scott_Meyers_Effective_Modern_C++.pdf`** | Smart pointers (`unique_ptr`), Move semantics, `constexpr`, `enum class` | **M1** |
| **`C++/dokumen.pub_c-software-design-design-principles-and-patterns-for-high-quality-software-1nbsped-9781098113162.pdf`** | Dependency Inversion, Strategy/Policy, `std::variant` State Machine | **M1** |
| **`Telecom/LTE Self-Organising Networks (SON) _ Network Management -- Hämäläinen S_, Sanneck H_, Sartori C_ (Eds_) -- John Wiley & Sons, Inc_, Chichester, West -- isbn13 9781119961772 -- a7737f84092f94de8b0d548f6336055c -- An.pdf`** | Các chương về *Mobility Management* & *Mobility Robustness Optimization (MRO)* | **M1, M4** |
| **`Linux/The Linux Programming Interface.pdf`** | Ch. 20–22 (Signals), Ch. 23 (Timers), Ch. 24–28 (`fork`/`exec`/`waitpid`), Ch. 49 & 54 (`mmap`, `shm_open`), Ch. 56–63 (Sockets, `epoll`, `signalfd`) | **M2, M3** |
| **`C++/C++ Concurrency in Action.pdf`** | Ch. 5 (C++ Memory Model & `std::atomic`), Ch. 7 (Lock-Free Data Structures) | **M3** |
| **`CSAPP_2016.pdf`** | Ch. 3 (Machine-level), Ch. 6 (Memory Hierarchy & Cache), Ch. 7 (Linking & ELF), Ch. 9 (Virtual Memory) | **M5** |
| **`C++/C++ High Performance_ Master the art of optimizing the -- Björn Andrist, Viktor Sehr -- 2nd edition, Erscheinungsort nicht ermittelbar, 2020 -- Packt -- isbn13 9781789341355 -- 38ab6b7d36589230549de6b977f06995 -- A.pdf`** | Data-Oriented Design (SoA vs AoS), Memory Management & Zero-allocation hot path | **M5** |
| **`Systems performance _ enterprise and the cloud -- Brendan Gregg -- Addison-Wesley Professional Computing series, 2, 2020 -- Addison-Wesley -- isbn13 9780136820154 -- 2ce3f264a69f7a2e59be05e579ac0986 -- Anna’s Archi.pdf`** | Ch. 2 (Methodologies), Ch. 6 (CPUs & FlameGraphs), Ch. 10 (Network), Ch. 13–15 (`perf`, `bpftrace`) | **M5** |
| **`Linux/Linux Kernel Development 3rd Edition Robert Love.pdf`** | Ch. 3 (`task_struct`), Ch. 5 (Syscalls), Ch. 11 (Timers), Ch. 12 (Memory), Ch. 13 (VFS), Ch. 17 (Modules) | **M2–M6** |
