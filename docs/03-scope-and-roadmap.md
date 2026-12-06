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

### Milestone 1 (Tuần 1–3): Domain Viễn thông & Modern C++ (Chưa đụng Syscall Linux khó)
- **Mục tiêu:** Xây dựng mô hình kênh truyền, L3 Filter, Event A3, UE/HO State Machine (`std::variant`) và RLF (`T310`/`T311`) chạy **đơn tiến trình tất định** với `random seed` cố định.
- **Trọng tâm học tập:** Làm chủ RAII, `std::unique_ptr`, `enum class`, `std::span`, tách Pure Domain Layer, GoogleTest, GDB cơ bản và `ASan+UBSan`.
- **Tiêu chí hoàn thành:** Toàn bộ unit test State Machine, Event A3 và RLF pass 100%; tái hiện được cả kịch bản Too-Late và Ping-Pong với cùng seed.

### Milestone 2 (Tuần 4–5): Đa tiến trình Linux & Giao thức X2 trên SCTP
- **Mục tiêu:** Xây dựng `Process Supervisor` (`fork`/`exec`/`waitpid`/`signalfd`) quản lý nhiều tiến trình `enb_node` (`epoll` + `timerfd`); cài đặt X2-lite qua **Linux Kernel SCTP multi-streaming**.
- **Trọng tâm học tập:** RAII bọc File Descriptor, `errno`/`EINTR`/`EAGAIN`, debug đa tiến trình GDB (`detach-on-fork`), quan sát `/proc/net/sctp/assocs` và bắt gói bằng `tshark`.
- **Tiêu chí hoàn thành:** Supervisor khởi tạo và thu hồi sạch sẽ N trạm khi thoát (`SIGINT`); 2 trạm thực hiện thành công 3 pha Handover qua SCTP loopback.

### Milestone 3 (Tuần 6–7): Air-Interface Simulator, Lock-Free SHM & Tuyến đường Google Maps
- **Mục tiêu:** Viết script Python tải sẵn tuyến đường & độ cao từ Google Routes + Elevation API lưu cục bộ; xây dựng `air_sim` ghi RSRP/SINR vào `/dev/shm` (`SeqLock`) và nhận lệnh chuyển cell qua `SPSC Ring Buffer`.
- **Trọng tâm học tập:** `shm_open`/`mmap`, C++ Memory Model (`acquire`/`release`), `alignas(64)`, kiểm chứng không data race bằng **ThreadSanitizer (TSan)** và không leak FD/SHM.
- **Tiêu chí hoàn thành:** Hệ thống đa tiến trình chạy 500+ UE trên tuyến đường thực tế; TSan sạch 100%; thoát không để sót file rác trong `/dev/shm`.

### Milestone 4 (Tuần 8–9): Bộ điều khiển Vòng kín MRO (`mro_ctrl`)
- **Mục tiêu:** Các `enb_node` gửi `RLF_INDICATION`, `HANDOVER_REPORT` và KPI về `mro_ctrl`; cài đặt Rule-based MRO tự động phân loại 4 lỗi chuyển giao và đẩy `ENB_CONFIG_UPDATE` (`CIO`/`TTT`) xuống các trạm.
- **Trọng tâm học tập:** Vòng kín SON/MRO chuẩn 3GPP TS 36.902, lưu trữ và đối chiếu KPI (SQLite/CSV) trên cùng kịch bản và `random seed`.
- **Tiêu chí hoàn thành:** Tỷ lệ RLF và Ping-Pong khi bật MRO giảm rõ rệt và đo đếm được so với khi tắt MRO trên cùng seed.

### Milestone 5 (Tuần 10): Tối ưu Hiệu năng SoA & Bản đồ Trực quan Google Maps JS
- **Mục tiêu:** Chuyển hot path của `air_sim` sang **SoA**, đo độ trễ `p50`/`p95`/`p99`, vẽ FlameGraph; dựng giao diện web Google Maps JS API hiển thị UE di chuyển, đường nối trạm phục vụ, nhấp nháy Handover và ghim đỏ điểm RLF (Trước vs Sau MRO).
- **Trọng tâm học tập:** Data-Oriented Design, kiểm tra ELF (`readelf`/`objdump`), profiling trên WSL2, WebSocket telemetry bridge.
- **Tiêu chí hoàn thành:** Đạt `p99 < 2 ms` ở quy mô benchmark; bản đồ trực quan hóa rõ sự biến mất của các điểm đỏ RLF sau khi MRO hội tụ.

### Milestone 6 (Tuần 11–12 — Nâng cao / Tùy chọn): Học tăng cường & Lab Kernel
- **Mục tiêu:** Tích hợp **Contextual Bandit / Q-Learning** bằng C++ để học `(CIO, TTT)` theo vận tốc UE; thực hiện lab nhỏ trên `WSL2-Linux-Kernel` (character device / `/proc` stats module hoặc eBPF).
- **Tiêu chí hoàn thành:** Bandit hội tụ tốt trên kịch bản hỗn hợp nhiều tốc độ; hoàn thành lab tương tác kernel an toàn.
