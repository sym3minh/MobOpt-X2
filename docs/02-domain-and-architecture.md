# 02 — Kiến thức Viễn thông, Kiến trúc Hệ thống & Thiết kế IPC

---

## Phần 1 — Kiến thức Viễn thông Cốt lõi (RAN, Event A3, X2 HO & MRO)

### 1.1. Các thực thể & Kênh truyền
- **UE (User Equipment):** Thuê bao di động chạy dọc tuyến đường.
- **eNodeB / gNodeB:** Trạm phát sóng quản lý cell, xử lý `Measurement Report` và chuyển giao.
- **Giao diện Uu:** Đường truyền vô tuyến giữa UE và trạm (do `air_sim` mô phỏng).
- **Giao diện X2 / Xn:** Kết nối trực tiếp giữa các trạm láng giềng (chạy trên Linux Kernel SCTP).

Tại mỗi bước thời gian $\Delta t$, RSRP và SINR được tính từ:
1. **Path Loss ($PL$):** Suy hao theo khoảng cách (Log-distance / COST-231 Hata).
2. **Terrain Loss ($L_{\text{terrain}}$):** Suy hao địa hình lấy từ dữ liệu độ cao Google Elevation API.
3. **Correlated Shadow Fading ($X_\sigma$):** Pha-đinh log-normal có tương quan không gian theo mô hình **Gudmundson**:
   $$X_\sigma(t + \Delta t) = \rho \cdot X_\sigma(t) + \sqrt{1 - \rho^2} \cdot w_t, \quad \rho = \exp\left(-\frac{v \cdot \Delta t}{d_{\text{corr}}}\right)$$
4. **Layer 3 Filtering (3GPP TS 36.331):** Lọc nhiễu tức thời trước khi xét chuyển giao:
   $$F_n = (1 - a) \cdot F_{n-1} + a \cdot M_n, \quad a = \left(\frac{1}{2}\right)^{k/4}$$

> **Quy tắc tính toán RF (Chiến lược 2 giai đoạn M1 → M5):** Không gọi `std::pow` / `std::log10` rải rác trong domain; mọi phép đổi miền và cộng công suất đều đi qua lớp hàm chung (`dbm_to_mw`, `mw_to_dbm`, và `db_sum` theo **Jacobian Logarithm / Log-Sum-Exp**: $\max(a, b) + 10\log_{10}(1 + 10^{-|a - b|/10})$, bỏ qua phép tính khi $|a - b| \ge 40\text{ dB}$). Cả tổng nhiễu SINR lẫn L3 Filter miền tuyến tính ($F_n = \text{db\_sum}(F_{n-1} + 10\log_{10}(1 - a),\; M_n + 10\log_{10}(a))$) đều quy về `db_sum()`.
> - **M1 (Golden Reference):** Cài bằng `double` chuẩn (`std::pow`/`std::log10`) làm mốc đối chiếu chính xác.
> - **M5 (Fast RF Math):** Thay backend hot path bằng các kỹ thuật số học nhúng/DSP không dùng `pow`/`log10`: phân thức bậc 2 $\max + \frac{C_1}{(|a-b| + C_2)^2 + C_3}$ cho `db_sum`, **Split Lookup Table (bảng tra Thô + Mịn)** cho `dB → tuyến tính`, và benchmark đối chiếu **fixed-point (Q15) + đếm bit 0 đầu (CLZ) + chuẩn hóa cơ số 2 + đa thức Horner** (mục tiêu sai số `< 0.1 dB` so với Golden Reference M1).

### 1.2. Điều kiện Chuyển giao Event A3
Event A3 kích hoạt khi trạm láng giềng ($n$) mạnh hơn trạm đang phục vụ ($p$) đủ lớn và giữ liên tục trong khoảng thời gian **`TTT` (Time-to-Trigger)**:
- **Entering:** $M_n + Ofn + Ocn - Hys > M_p + Ofp + Ocp + Off$
- **Leaving:** $M_n + Ofn + Ocn + Hys < M_p + Ofp + Ocp + Off$

Trong đó: **`Hys`** (Hysteresis, dB) chống dao động; **`Off`** (A3 Offset, dB); **`TTT`** (ms); và **`Ocn` (CIO — Cell Individual Offset)** là tham số bù riêng cho từng cặp trạm có hướng $p \to n$ (**đòn bẩy chính của MRO**).

### 1.3. Quy trình X2 Handover (3 Pha) & RLF (`T310` / `T311`)

```mermaid
sequenceDiagram
    participant UE as "UE (air_sim)"
    participant SRC as "Source eNB (Node A)"
    participant TGT as "Target eNB (Node B)"

    Note over UE,SRC: Pha 1: Preparation
    UE->>SRC: Measurement Report (Event A3)
    SRC->>TGT: X2AP: HANDOVER REQUEST
    TGT-->>SRC: X2AP: HANDOVER REQUEST ACK

    Note over UE,TGT: Pha 2: Execution
    SRC->>UE: RRCConnectionReconfiguration
    SRC->>TGT: X2AP: SN STATUS TRANSFER

    Note over UE,TGT: Pha 3: Completion
    UE->>TGT: RRCConnectionReconfigurationComplete
    TGT->>SRC: X2AP: UE CONTEXT RELEASE
```

**Phát hiện RLF:** Khi SINR xuống dưới `Q_out` liên tiếp `N310` lần, bộ đếm **`T310`** chạy. Nếu không phục hồi vượt `Q_in` đủ `N311` lần trước khi `T310` hết hạn, **RLF xảy ra** và UE chuyển sang thủ tục tìm cell phục hồi `RRC Connection Re-establishment` (`T311`).

### 1.4. Phân loại 4 Sự cố & Vòng kín MRO (3GPP TS 36.902)

| Loại sự cố | Dấu hiệu nhận biết qua X2 (`RLF INDICATION` / `HANDOVER REPORT`) | Hành động MRO |
| :--- | :--- | :--- |
| **Too-Late HO** | RLF ở Source Cell A trước khi kịp HO, sau đó UE re-establish tại Neighbor B. | **Tăng `CIO(A -> B)`** (hoặc giảm `TTT`). |
| **Too-Early HO** | RLF ở Target Cell B ngay sau khi HO từ A sang B, UE re-establish lại về Cell A. | **Giảm `CIO(A -> B)`** (hoặc tăng `TTT`). |
| **HO to Wrong Cell** | RLF ngay sau khi HO `A -> B`, nhưng UE re-establish ở Cell thứ ba C. | **Giảm `CIO(A -> B)`**, cân nhắc **tăng `CIO(A -> C)`**. |
| **Ping-Pong HO** | UE chuyển `A -> B -> A` với thời gian lưu trú ở B rất ngắn (`< 1–2 s`). | **Tăng `Hys` / `TTT`** hoặc giảm đối xứng `CIO(A <-> B)`. |

---

## Phần 2 — Kiến trúc Hệ thống Đa tiến trình & Thiết kế C++

```mermaid
flowchart TB
    GEO["Offline Geo Fetcher\n(Google Routes + Elevation)"] -->|Local Cache| AIR["air_sim\n(UE Mobility + RSRP/SINR Writer)"]
    SUP["Process Supervisor\n(fork / exec / waitpid / signalfd)"] -.->|Controls| AIR
    SUP -.->|Controls| ENB["enb_node x N\n(epoll + timerfd + A3 + HO FSM)"]
    SUP -.->|Controls| MRO["mro_ctrl\n(KPI + MRO Closed-Loop)"]

    AIR -->|"POSIX SHM (/dev/shm)\nSeqLock Broadcast"| ENB
    ENB -->|"SPSC Ring (SHM)\nHO Commands"| AIR
    ENB <-->|"X2-lite over Linux SCTP\n(Multi-Streaming)"| ENB
    ENB -->|"RLF / HO / KPI Reports"| MRO
    MRO -->|"CIO / TTT Updates"| ENB
    MRO -->|"WebSocket Telemetry"| UI["Web Visualizer\n(Google Maps JS API)"]
```

### Tách lớp Phần mềm C/C++17 & Data-Oriented Design
- **Pure Domain Layer (C++17 — Static Library `libmobopt_domain.a`):** Chứa toán học kênh truyền, L3 Filter, Event A3, UE/HO State Machine (`std::variant`, `std::optional`) và thuật toán MRO — **0 lời gọi syscall Linux**, 100% tất định và kiểm thử được bằng GoogleTest.
- **X2 Binary Wire Layer (C11 thuần — Shared Library `libmobopt_x2wire.so`):** Đóng gói/giải mã khung bản tin X2 nhị phân qua giao diện `extern "C"`, giúp luyện C thuần, struct alignment và dynamic linking (`-fPIC`, `RPATH`).
- **Linux Infrastructure Layer (C++17):** Bọc `epoll`, `timerfd`, `signalfd`, `open`/`mmap`, `shm_open` và SCTP/TCP socket bằng các class **RAII move-only** (tự `close`/`munmap` khi hủy, xử lý chuẩn `EINTR`/`EAGAIN`).
- **Concurrency & Data-Oriented Design:**
  - `air_sim` dùng **SoA (Structure of Arrays)** kết hợp **Thread Pool (`std::thread` + `std::mutex` + `std::condition_variable`)** chia 5.000 UE cho 4 nhân CPU tính song song; nạp file độ cao `elevation_grid.bin` bằng **file-backed `mmap(PROT_READ, MAP_PRIVATE)`**.
  - `mro_ctrl` tách luồng I/O nhận KPI và luồng tối ưu/lưu SQLite qua hàng đợi an toàn luồng; đẩy dữ liệu sang Web UI qua **TCP `SOCK_STREAM` non-blocking (`epoll` Edge-Triggered)** để đối chiếu trực tiếp với SCTP.
  - Dùng `alignas(64)` tránh False Sharing và **Custom Fixed-size Memory Pool** cho các object sự kiện Handover thay vì `new`/`delete` trên hot path.

---

## Phần 3 — Thiết kế IPC: POSIX Shared Memory & X2-lite SCTP

### 3.1. POSIX Shared Memory (`/dev/shm`)
- **Bố cục vùng nhớ:** Control Header (`alignas(64)`) + Radio Snapshot Table (1 writer `air_sim`, N readers `enb_node`) + Per-Node Command `SPSC Ring Buffer` (`enb_node` → `air_sim`).
- **Đồng bộ Lock-Free:**
  - **SeqLock** cho Snapshot RSRP/SINR: Writer tăng `seq` lên số lẻ trước khi ghi, lên số chẵn sau khi ghi (`acquire`/`release`). Các trường dữ liệu bên trong dùng `std::atomic<T>` (`memory_order_relaxed`) để hợp lệ tuyệt đối theo chuẩn C++17 và **ThreadSanitizer (TSan)**.
  - **SPSC Ring Buffer** với `write_idx` và `read_idx` đặt cách nhau bởi `alignas(64)`.
- **Quy tắc vàng SHM:** Mọi struct phải thỏa `std::is_trivially_copyable_v<T>`; **cấm tuyệt đối** dùng con trỏ thô (`T*`), `std::vector`, `std::string` hoặc hàm ảo trong vùng nhớ chia sẻ.

### 3.2. Giao thức X2-lite trên Linux Kernel SCTP (`IPPROTO_SCTP`)
- **Tại sao chọn SCTP:** Giữ nguyên ranh giới bản tin (không phải tự parse luồng byte như TCP), có **multi-streaming** loại bỏ Head-of-Line blocking giữa các UE, và tích hợp sẵn heartbeat giám sát liên kết. Bật `SCTP_NODELAY = 1` để tránh trễ Nagle.
- **Quy hoạch Stream:**
  - `Stream 0`: Bản tin quản lý (`X2_SETUP_REQ/RESP`, `ENB_CONFIG_UPDATE` cho `CIO`/`TTT`, `KPI_REPORT`).
  - `Stream 1..K`: Bản tin theo UE (`stream_id = 1 + (ue_id % K)`) mang `HO_REQUEST`, `HO_REQUEST_ACK`, `SN_STATUS_TRANSFER`, `UE_CONTEXT_RELEASE`, `RLF_INDICATION`, `HANDOVER_REPORT`.
- **Khung bản tin nhị phân gọn:** Header cố định (`magic`, `version`, `msg_type`, `payload_len`, `ue_id`, `seq_num`, `tx_timestamp_ns`) — trường `tx_timestamp_ns` lấy từ `CLOCK_MONOTONIC_RAW` giúp đo chính xác độ trễ xử lý X2 `p99` giữa hai tiến trình.
