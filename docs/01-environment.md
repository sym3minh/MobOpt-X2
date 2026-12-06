# 01 — Môi trường, Hướng dẫn WSL2 & Chuẩn Kỹ thuật

## 1. Cấu hình Phần cứng & Hệ điều hành Thực tế

Thông số đã kiểm tra trực tiếp trên máy phát triển:

| Thành phần | Thông số thực tế | Ghi chú |
| :--- | :--- | :--- |
| **Host OS** | Windows 10 Pro (Build 19045) | Chạy trình duyệt (Google Maps UI) và IDE/Editor. |
| **CPU** | Intel Core i7-4810MQ @ 2.80 GHz (4 cores / 8 threads) | Kiến trúc Haswell, hỗ trợ **AVX2**. |
| **RAM** | ~16 GB trên Windows; WSL2 được cấp **7.7 GiB RAM + 2.0 GiB Swap** | Đủ chạy 7–19 tiến trình trạm + hàng nghìn UE + Sanitizers. |
| **WSL2 Distro chính** | **Ubuntu 24.04.1 LTS (Noble Numbat)** (`glibc`) | Dùng làm môi trường dev chuẩn *(tránh `kiri` Alpine `musl`)*. |
| **WSL2 Kernel** | `6.18.58.1-microsoft-standard-WSL2` (`x86_64`) | Đã có sẵn `sctp.ko` (`CONFIG_IP_SCTP=m`, không bị blacklist). |
| **Công cụ đã có sẵn** | `gcc/g++ 13.3.0`, `cmake 3.28.3`, `gdb 15.1`, `python3 3.12.3` | Có sẵn trong Ubuntu 24.04. |
| **Cần cài thêm ở M0** | `libsctp-dev`, `lksctp-tools`, `libgtest-dev`, `ninja-build`, `pkg-config`, `clang`, `clang-tidy`, `clang-format`, `valgrind`, `strace`, `tcpdump`, `tshark` | Cài một lần bằng `sudo apt install` ở đầu Milestone 0. |

---

## 2. Hướng dẫn Làm việc theo Cách 2 (`~/projects/MobOpt-X2` trong WSL2) cho Người mới Linux

Bạn đã chọn **Cách 2**: đặt mã nguồn làm việc bên trong hệ thống tệp `ext4` gốc của Ubuntu WSL2 (`~/projects/MobOpt-X2`) để tốc độ biên dịch, chạy test và thao tác Git nhanh nhất, tránh nghẽn cổ chai qua cầu nối `/mnt/d`.

### 2.1. Hai điểm cần biết trước khi chuyển vào WSL2
1. **Tài khoản Ubuntu hiện tại:** Hệ thống WSL2 Ubuntu trên máy bạn hiện đang mặc định đăng nhập bằng `root` và thư mục `/home` đang trống. Khi bắt đầu **Milestone 0**, chúng ta sẽ tạo một tài khoản người dùng thường (có quyền `sudo`) để đường dẫn chuẩn là `/home/<tên-user>/projects/MobOpt-X2` (viết tắt là `~/projects/MobOpt-X2`).
2. **Không cần gõ code bằng Vim/Nano trong terminal:**
   - Từ Windows, bạn mở thẳng thư mục WSL2 bằng **VS Code (Remote - WSL)** hoặc truy cập qua đường dẫn mạng nội bộ `\\wsl.localhost\Ubuntu\home\<tên-user>\projects\MobOpt-X2` trong File Explorer / IDE bất kỳ.
   - **Kho sách PDF (`docs/references/`, ~60 MB):** Nên giữ nguyên ở ổ `D:\LinCMap Project\MobOpt-X2\docs\references` (hoặc tạo symlink vào WSL2 nếu cần) để dễ mở đọc trên Windows mà không làm phình ổ đĩa ảo WSL2.

### 2.2. 10 lệnh Linux cơ bản dùng hàng ngày
| Lệnh | Ý nghĩa đơn giản |
| :--- | :--- |
| `pwd` | In ra thư mục hiện tại bạn đang đứng (*Print Working Directory*). |
| `ls -la` | Liệt kê tất cả file & thư mục (kể cả file ẩn bắt đầu bằng dấu `.`). |
| `cd <đường_dẫn>` | Di chuyển vào thư mục (`cd ~` về thư mục cá nhân, `cd ..` lùi ra 1 cấp). |
| `mkdir -p <tên>` | Tạo thư mục mới (tự tạo luôn thư mục cha nếu chưa có). |
| `cp` / `mv` / `rm` | Copy / Di chuyển (hoặc đổi tên) / Xóa file (`rm -rf` xóa cả thư mục, dùng cẩn thận). |
| `cat` / `less <file>` | Xem nhanh nội dung file (`less` cho phép cuộn trang, bấm `q` để thoát). |
| `ps aux` | Xem danh sách các tiến trình đang chạy (sẽ dùng nhiều ở M2 khi chạy nhiều `enb_node`). |
| `kill -TERM <pid>` | Gửi tín hiệu yêu cầu tiến trình có mã `<pid>` dừng lại an toàn. |
| `man <lệnh/hàm>` | Mở tài liệu hướng dẫn gốc của Linux (ví dụ `man 7 sctp`, `man 2 epoll_wait`). |
| `sudo <lệnh>` | Chạy lệnh với quyền quản trị (ví dụ `sudo apt install ...`, `sudo modprobe sctp`). |

---

## 3. Các Lưu ý Đặc thù trên WSL2

1. **Nạp module SCTP:** Khi mới bật WSL2, `lsmod` chưa hiện `sctp` do kernel chưa nạp sẵn. Chạy `sudo modprobe sctp` (hoặc module tự nạp khi code mở socket `IPPROTO_SCTP`). Kiểm tra trạng thái sống của kết nối bằng `cat /proc/net/sctp/assocs` và `cat /proc/net/sctp/eps`.
2. **Không dùng busy-polling:** Trên CPU 4 nhân, toàn bộ tiến trình phải chờ sự kiện thụ động qua `epoll_wait` + `timerfd` thay vì vòng lặp `while(true)` kiểm tra liên tục.
3. **Dọn dẹp `/dev/shm`:** Bộ nhớ chia sẻ POSIX nằm ở `/dev/shm`. Nếu tiến trình bị tắt đột ngột (`kill -9`), vùng nhớ vẫn chiếm RAM; cần dùng `signalfd` bắt `SIGINT`/`SIGTERM` để gọi `shm_unlink` khi thoát.
4. **Giới hạn `perf` trên WSL2:** Các bộ đếm phần cứng (PMU cache-misses) thường bị Hyper-V ẩn; hãy dùng `perf record -e cpu-clock -F 999 -g` hoặc Valgrind `callgrind`/`cachegrind`.
5. **Bảo mật Google Maps API:** API key chỉ đặt trong `.env` (đã có trong `.gitignore`). Luôn gọi Routes & Elevation API **ngoại tuyến** (lưu cache cục bộ), tuyệt đối không gọi REST API trong vòng lặp mô phỏng.

---

## 4. Quy chuẩn Biên dịch, Debug, Kiểm tra Bộ nhớ & Đo Hiệu năng

### Build Profiles (CMake + Ninja)
- **Cờ cảnh báo bắt buộc:** `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` (chuẩn C++20).
- **`Debug` (`-O0 -g3`):** Dùng khi step-by-step trong GDB.
- **`ASan+UBSan` (`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`):** Bắt lỗi tràn bộ đệm, use-after-free, memory leak và Undefined Behavior.
- **`TSan` (`-O2 -g -fsanitize=thread`):** Bắt lỗi data race trên `SeqLock`, `SPSC Ring Buffer` và `std::atomic` *(chạy riêng, không bật chung với ASan)*.
- **`RelWithDebInfo` (`-O2 -g -march=native`):** Dùng để đo hiệu năng thực tế và tận dụng AVX2.

### Công cụ Kiểm tra & Quan sát
- **Khám phá ELF binary:** `ldd <bin>` (thư viện `.so`), `nm -C <bin>` (symbols), `readelf -h -S <bin>` (ELF sections), `objdump -d -S <bin>` (assembly).
- **Debug đa tiến trình (GDB):** Dùng `set detach-on-fork off`, `info inferiors`, `inferior <id>` để debug đồng thời `Supervisor` và các `enb_node` con; bật `ulimit -c unlimited` để phân tích core dump.
- **Kiểm tra rò rỉ bộ nhớ & File Descriptor:** `valgrind --leak-check=full --track-fds=yes <bin>` (trên bản `Debug`).
- **Truy vết Syscall & Gói tin SCTP:** `strace -f -c <bin>`, `ss -S`, `sudo tcpdump -i lo sctp -w x2.pcap` hoặc `tshark -i lo -f "sctp"`.
- **Đo độ trễ đuôi (`p50`/`p95`/`p99`):** Dùng `clock_gettime(CLOCK_MONOTONIC_RAW, &ts)` ghi vào mảng/histogram cấp phát sẵn (zero-allocation).
