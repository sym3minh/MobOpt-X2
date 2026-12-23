# Tiến độ Dự án — MobOpt-X2

> **Cập nhật lần cuối:** 2026-12-20  
> **Giai đoạn hiện tại:** **Milestone 1 (M1)** — Đã đóng **Milestone 0** (hoàn thành `0.1` → `0.3`, **bỏ qua hoàn toàn Bước `0.4`** để vào thẳng M1).  
> **Repo làm việc chính (WSL2 `ext4`):** `/home/vuxhen/projects/MobOpt-X2` (truy cập từ Windows/Antigravity qua ổ đĩa đã map `W:`).

---

## 1. Quy ước Làm việc cho Phiên Chat Mới (Handoff Notes)

- **Cách phối hợp bắt buộc:** Người học muốn **tự gõ lệnh trong terminal Ubuntu WSL2 và tự tạo/sửa file theo hướng dẫn từng bước** để luyện tay Linux & C++17. AI hướng dẫn ngắn gọn từng bước, giải thích ý nghĩa các lệnh/cờ, **không tự ý chạy lệnh cài đặt hay tự viết hết code thay người học** trừ khi được yêu cầu trực tiếp.
- **Trình độ hiện tại:**
  - C/C++: đã biết cơ bản con trỏ, `struct`, OOP; đang bồi đắp RAII, smart pointers và C++17.
  - Linux: mới bắt đầu từ con số 0.
- **Mẹo mở đầu phiên chat mới:** Nhắn *"Đọc `PROGRESS.md` rồi hướng dẫn tôi bắt đầu Milestone 1"* (hoặc bước hiện tại đang dở).

---

## 2. Các Quyết định Cốt lõi đã Chốt

- **Chuẩn ngôn ngữ:** **C++17** (không dùng C++20) kết hợp **C11 thuần** cho module đóng gói bản tin X2 nhị phân (`libmobopt_x2wire.so`).
- **Môi trường phát triển:** **Cách 2** — code & build nằm trong hệ thống tệp `ext4` của Ubuntu 24.04 WSL2 (`/home/vuxhen/projects/MobOpt-X2`), máy chủ Windows 10 Pro (i7-4810MQ 4C/8T AVX2, 16 GB RAM / 7.7 GiB WSL2), Kernel `6.18.58.1-microsoft-standard-WSL2` (có sẵn `sctp.ko`).
- **Cấu trúc tài liệu:** Gọn nhẹ gồm `README.md`, `PROGRESS.md` và 4 file trong `docs/` (`00` → `03`) đã đồng bộ hoàn toàn sang C++17 & C11.
- **Chiến lược học:** Bỏ mini-kata rời rạc bên ngoài; đi thẳng vào dự án theo thứ tự **M0 (`0.1`→`0.3`, bỏ qua `0.4`) → M1 (C++17 thuần) → M2 → M6**.
- **Thao tác build:** Tự gõ lệnh `cmake -G Ninja -B ...` bằng tay trên terminal Ubuntu, **không tạo `CMakePresets.json`**.
- **5 bổ sung lộ trình đã chốt để phủ đủ 11 mục tiêu học tập:**
  1. Multithreading C++17 trong cùng tiến trình (`std::thread`, `std::mutex`, `std::condition_variable`, Thread Pool ở `air_sim` & hàng đợi ở `mro_ctrl`).
  2. Module C11 thuần (`extern "C"`) biên dịch dạng Shared Library (`.so`) song song với Static Library (`.a`).
  3. Low-level POSIX File I/O (`open`/`write`/`fsync`) và file-backed `mmap(PROT_READ, MAP_PRIVATE)` cho lưới độ cao `elevation_grid.bin`.
  4. Tự cài đặt Custom Fixed-size Memory Pool / Arena Allocator (M5).
  5. Cầu nối Telemetry dùng TCP `SOCK_STREAM` non-blocking (`epoll` Edge-Triggered) đối chiếu với SCTP + quan sát kernel xuyên suốt (`/proc`, `/sys`, `sysctl`) và `clang-format`/`clang-tidy`.

---

## 3. Chi tiết Tiến độ Milestone 0 (Bước `0.1` → `0.4`)

| Bước | Tên bước | Nội dung cụ thể | Trạng thái |
| :-: | :--- | :--- | :---: |
| **0.1** | Tạo user Linux chuẩn trên Ubuntu WSL2 | Tạo user thường `vuxhen` (có quyền `sudo`), ghi `/etc/wsl.conf` (`[user] default=vuxhen`), `wsl --shutdown`, kiểm chứng `whoami` = `vuxhen`, `pwd` = `/home/vuxhen`. | **Đã xong** |
| **0.2** | Cài toolchain & kiểm chứng `sctp.ko` | Cài qua `apt`: `build-essential`, `ninja-build`, `pkg-config`, `libsctp-dev`, `lksctp-tools`, `libgtest-dev`, `clang`, `clang-tidy`, `clang-format`, `valgrind`, `strace`, `tcpdump`, `tshark` (đã có sẵn `gcc 13.3`, `cmake 3.28.3`, `gdb 15.1`, `git 2.43`, `python3 3.12`); xác minh `/usr/include/netinet/sctp.h`, `libsctp.so`, `GTestConfig.cmake` và nạp `sctp`. | **Đã xong** |
| **0.3** | Đưa repo vào WSL2, khởi tạo Git & nối Windows | Tạo `/home/vuxhen/projects/MobOpt-X2`, chép `.gitignore`, `README.md`, `docs/00`–`03`, khởi tạo Git nhánh `main` + commit đầu tiên, map ổ đĩa `W:` vào Antigravity, và đồng bộ toàn bộ docs sang bản C++17 & C11. | **Đã xong** |
| **0.4** | Dựng khung build CMake + Ninja + GoogleTest đầu tiên | **Bỏ qua hoàn toàn** theo quyết định của người học (không làm `smoke_test.cpp`, không dùng `CMakePresets.json`). Khung `CMakeLists.txt` sẽ dựng trực tiếp khi vào Milestone 1 và chạy lệnh CMake bằng tay. | **Bỏ qua** |

> **Lưu ý khi sang M1:** Các thay đổi ở `README.md`, `docs/00`–`03` và `PROGRESS.md` hiện vẫn chưa commit trên nhánh `main` — có thể commit chốt mốc tài liệu ngay đầu Milestone 1.

---

## 4. Bước Tiếp Theo (Hiện tại: Milestone 1)

- [ ] **Milestone 1 (Tuần 1–3):** Lập kế hoạch triển khai chi tiết, tạo `CMakeLists.txt` trực tiếp cho dự án (chạy lệnh `cmake` bằng tay), và xây dựng thư viện tĩnh `libmobopt_domain.a` bằng **C++17 thuần** (mô hình kênh truyền, L3 Filter, Event A3, UE/HO State Machine với `std::variant`/`std::optional`, RLF `T310`/`T311` + GoogleTest).

---

## 5. Nhật ký Phiên Làm Việc

| Ngày | Nội dung đã làm | Kết quả |
| :--- | :--- | :--- |
| 2026-12-06 | Kiểm tra SCTP trên WSL2, chốt kiến trúc & lộ trình C++17/C11 + 5 bổ sung, hoàn thành M0 Bước `0.1` → `0.3`, kết nối folder WSL2 vào Antigravity, đồng bộ `docs/` sang C++17 và tạo `PROGRESS.md`. | Hoàn thành `0.1` → `0.3`. |
| 2026-12-20 | Quyết định **bỏ qua hoàn toàn Bước `0.4`** (không làm khung smoke test, không tạo `CMakePresets.json`, tự gõ lệnh CMake bằng tay). | Đóng Milestone 0, sẵn sàng vào thẳng **Milestone 1**. |
