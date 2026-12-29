# 03 — Phạm vi Dự án (MVP) & Lộ trình 8–12 Tuần

> **Lưu ý:** Tài liệu này xác định **phạm vi (In-Scope vs Non-Goals)** và **các mốc học tập lớn (Milestones M0–M6)**. Kế hoạch triển khai chi tiết (*Implementation Plan*) sẽ được lập riêng cho từng Milestone khi bắt đầu thực hiện.

---

## 1. Phạm vi MVP vs Non-Goals & Ngân sách Quy mô

| Trong phạm vi (In-Scope) | Ngoài phạm vi (Non-Goals — Chủ động bỏ qua) |
| :--- | :--- |
| Di động UE trên tuyến đường thực tế + Path Loss + Elevation + Gudmundson Fading. | Mô phỏng tầng vật lý OFDM (RB scheduling, HARQ bit-level), Ray-Tracing 3D. |
| L3 Filter, Event A3, X2 Handover 3 pha, RLF (`T310`/`T311`), vòng kín MRO. | Core Network EPC/5GC (MME/SGW/AMF), trình biên dịch ASN.1 PER đầy đủ. |
| Đa tiến trình Linux (`fork`/`exec`/`epoll`/`timerfd`), X2-lite SCTP, POSIX SHM lock-free. | Chạy phân tán nhiều máy vật lý qua mạng LAN/WAN. |
| Gọi Google Routes & Elevation API **ngoại tuyến** (lưu cache) + Maps JS UI. | Gọi Google Maps REST API trực tiếp trong vòng lặp mô phỏng. |

### Ngân sách Quy mô trên Máy Hiện tại (i7-4810MQ / 7.7 GiB WSL2)
- **Debug / Sanitizers:** `3 – 7` trạm `enb_node`, `100 – 500` UE.
- **Benchmark / Release:** `7 – 19` trạm `enb_node`, `1,000 – 5,000` UE, mục tiêu độ trễ chuyển giao X2/SCTP **`p99 < 2 ms`**.

---

## 2. Lộ trình 6 Mốc Học tập (8–12 Tuần)

Lộ trình được thiết kế **đi từ C++ thuần khiết đến Linux System Programming** — bỏ qua các bài tập nháp (mini-kata) rời rạc bên ngoài, mọi thứ đều xây thẳng vào dự án chính:

### Milestone 0 (Khởi động — Vài buổi đầu): Thiết lập WSL2 & Khung Dự án
- **Mục tiêu:** Tạo user chuẩn (non-root) trong Ubuntu WSL2, đưa repo vào `~/projects/MobOpt-X2` (**Cách 2**), làm quen các lệnh terminal cơ bản, cài gói `apt` (`libsctp-dev`, `ninja-build`, `clang`, `libgtest-dev`, `valgrind`, `tshark`), nạp `sctp.ko`, và dựng khung CMake + GoogleTest build chạy thử thành công.
- **Tiêu chí hoàn thành:** Build và chạy được test rỗng đầu tiên trên `~/projects/MobOpt-X2` bằng CMake + Ninja; `checksctp` báo hỗ trợ SCTP.

### Milestone 1 (Tuần 1–3): Domain Viễn thông & Modern C++17 (Chưa đụng Syscall Linux khó)
- **Mục tiêu:** Xây dựng thư viện tĩnh `libmobopt_domain.a` gồm mô hình kênh truyền, L3 Filter, Event A3, UE/HO State Machine (`std::variant`, `std::optional`) và RLF (`T310`/`T311`) chạy **đơn tiến trình tất định** với `random seed` cố định.
- **Trọng tâm học tập:** Làm chủ **C++17** (RAII, `std::unique_ptr`, `enum class`, `std::string_view`, structured bindings), tách Pure Domain Layer, GoogleTest, `clang-format`/`clang-tidy`, GDB cơ bản và `ASan+UBSan`.
- **Tiêu chí hoàn thành:** Toàn bộ unit test State Machine, Event A3 và RLF pass 100%; tái hiện được cả kịch bản Too-Late và Ping-Pong với cùng seed.

### Milestone 2 (Tuần 4–5): Đa tiến trình Linux, C11 Shared Lib & Giao thức X2 trên SCTP
- **Mục tiêu:** Viết module đóng gói bản tin X2 nhị phân bằng **C11 thuần (`extern "C"`)** dạng **Shared Library (`libmobopt_x2wire.so`)**; xây dựng `Process Supervisor` (`fork`/`exec`/`waitpid`/`signalfd`) quản lý nhiều tiến trình `enb_node` (`epoll` + `timerfd`) nói chuyện qua **Linux Kernel SCTP multi-streaming**.
- **Trọng tâm học tập:** C11 ABI & Linking (`.a` vs `.so`, `-fPIC`, `RPATH`, `ldd`/`nm`), RAII bọc File Descriptor, `errno`/`EINTR`/`EAGAIN`, debug đa tiến trình GDB (`detach-on-fork`), quan sát kernel (`/proc/<pid>/fd`, `/proc/net/sctp/assocs`, `/sys/module/sctp/`) và bắt gói bằng `tshark`.
- **Tiêu chí hoàn thành:** Supervisor khởi tạo và thu hồi sạch sẽ N trạm khi thoát (`SIGINT`); 2 trạm thực hiện thành công 3 pha Handover qua SCTP loopback.

### Milestone 3 (Tuần 6–7): Air-Interface Simulator, Lock-Free SHM, File I/O & Multithreading
- **Mục tiêu:** Viết script Python tải sẵn tuyến đường & độ cao từ Google Routes + Elevation API lưu cục bộ; xây dựng `air_sim` nạp lưới độ cao `elevation_grid.bin` bằng **file-backed `mmap(PROT_READ, MAP_PRIVATE)`**, ghi log sự kiện nhị phân bằng POSIX File I/O (`open`/`write`/`fsync`), dùng **Thread Pool (`std::thread` + `std::mutex` + `std::condition_variable`)** tính song song kênh truyền, và truyền RSRP sang `enb_node` qua `/dev/shm` (`SeqLock` + `SPSC Ring Buffer`).
- **Trọng tâm học tập:** POSIX File I/O & `mmap`, Multithreading C++17, C++ Memory Model (`acquire`/`release`), `alignas(64)`, quan sát `/proc/<pid>/maps`, kiểm chứng không data race bằng **ThreadSanitizer (TSan)** và không leak FD/SHM.
- **Tiêu chí hoàn thành:** Hệ thống đa tiến trình chạy 500+ UE trên tuyến đường thực tế; TSan sạch 100%; thoát không để sót file rác trong `/dev/shm`.

### Milestone 4 (Tuần 8–9): Bộ điều khiển Vòng kín MRO (`mro_ctrl`)
- **Mục tiêu:** Các `enb_node` gửi `RLF_INDICATION`, `HANDOVER_REPORT` và KPI về `mro_ctrl`; tách luồng I/O và luồng xử lý/ghi SQLite qua hàng đợi an toàn luồng (`std::mutex` + `std::condition_variable`); cài đặt Rule-based MRO tự động phân loại 4 lỗi chuyển giao và đẩy `ENB_CONFIG_UPDATE` (`CIO`/`TTT`) xuống các trạm.
- **Trọng tâm học tập:** Vòng kín SON/MRO chuẩn 3GPP TS 36.902, Producer-Consumer đa luồng tránh deadlock, lưu trữ và đối chiếu KPI (SQLite/CSV) trên cùng kịch bản và `random seed`.
- **Tiêu chí hoàn thành:** Tỷ lệ RLF và Ping-Pong khi bật MRO giảm rõ rệt và đo đếm được so với khi tắt MRO trên cùng seed.

### Milestone 5 (Tuần 10): Tối ưu Bộ nhớ/Hiệu năng, TCP Non-Blocking & Bản đồ Google Maps JS
- **Mục tiêu:** Chuyển hot path của `air_sim` sang **SoA**, cài đặt **Custom Fixed-size Memory Pool / Arena Allocator** cho object sự kiện Handover để benchmark so với `new`/`delete`, thay thế `std::pow`/`std::log10` trên hot path bằng **Fast RF Math** (phân thức bậc 2 Jacobian cho `db_sum`, **Split Lookup Table Thô + Mịn** cho `dB → tuyến tính`, và mini-benchmark **fixed-point Q15 + CLZ + Horner**), đo độ trễ `p50`/`p95`/`p99` và vẽ FlameGraph; xây dựng cầu nối Telemetry bằng **TCP `SOCK_STREAM` non-blocking (`epoll` Edge-Triggered)** nối lên giao diện web Google Maps JS API (hiển thị UE, Handover, ghim đỏ RLF Trước vs Sau MRO).
- **Trọng tâm học tập:** Data-Oriented Design, Custom Allocator, số học fixed-point / Fast RF Math (CLZ, đa thức Horner, Split LUT, Jacobian Logarithm), so sánh trực tiếp TCP byte-stream (partial read/write) vs SCTP, kiểm tra ELF (`readelf`/`objdump`), profiling trên WSL2.
- **Tiêu chí hoàn thành:** Có số liệu so sánh trước/sau tối ưu (đạt `p99 < 2 ms` ở quy mô benchmark); Fast RF Math đạt sai số `< 0.1 dB` so với Golden Reference M1 và cải thiện rõ rệt thời gian chạy trên hot path; bản đồ trực quan hóa rõ sự biến mất của các điểm đỏ RLF sau khi MRO hội tụ.

### Milestone 6 (Tuần 11–12 — Nâng cao / Tùy chọn): Học tăng cường & Lab Kernel
- **Mục tiêu:** Tích hợp **Contextual Bandit / Q-Learning** bằng C++ để học `(CIO, TTT)` theo vận tốc UE; thực hiện lab nhỏ trên `WSL2-Linux-Kernel` (character device / `/proc` stats module hoặc eBPF).
- **Tiêu chí hoàn thành:** Bandit hội tụ tốt trên kịch bản hỗn hợp nhiều tốc độ; hoàn thành lab tương tác kernel an toàn.
