#pragma once

#include "mobopt/domain/types.hpp"

#include <cstdint>
#include <string_view>

namespace mobopt::domain {

enum class RlfState : std::uint8_t {
    InSync = 0,
    T310Running,
    Reestablishing,
    RrcIdle,
};

enum class RlfEvent : std::uint8_t {
    None = 0,
    T310Started,
    Recovered,
    RlfDeclared,
    T311Expired,
};

[[nodiscard]] std::string_view to_string(RlfState state) noexcept;
[[nodiscard]] std::string_view to_string(RlfEvent event) noexcept;

// Pure 3GPP TS 36.331 out-of-sync / in-sync predicates
[[nodiscard]] bool is_out_of_sync(double sinr_db, const RlfParams& params) noexcept;
[[nodiscard]] bool is_in_sync(double sinr_db, const RlfParams& params) noexcept;

// Deterministic per-UE RLF detector (Q_out/Q_in, N310/N311, T310/T311 in integer ms)
class RlfDetector {
public:
    RlfDetector() noexcept = default;
    explicit RlfDetector(RlfParams params) noexcept;

    // Processes one SINR sample at now_ms and returns any state transition event
    [[nodiscard]] RlfEvent evaluate(SimTimeMs now_ms, double sinr_db) noexcept;

    // External hooks used by HoFsm (e.g., T304 expiry enters T311; RRC re-establishment succeeds)
    void start_reestablishment(SimTimeMs now_ms) noexcept;
    void notify_reestablished() noexcept;

    void set_params(RlfParams params) noexcept;
    [[nodiscard]] const RlfParams& params() const noexcept;
    void reset() noexcept;

    [[nodiscard]] RlfState state() const noexcept;
    [[nodiscard]] int out_of_sync_count() const noexcept;
    [[nodiscard]] int in_sync_count() const noexcept;

private:
    [[nodiscard]] RlfEvent handle_in_sync(SimTimeMs now_ms, double sinr_db) noexcept;
    [[nodiscard]] RlfEvent handle_t310_running(SimTimeMs now_ms, double sinr_db) noexcept;
    [[nodiscard]] RlfEvent handle_reestablishing(SimTimeMs now_ms) noexcept;

    RlfParams params_{};
    RlfState state_ = RlfState::InSync;
    int out_of_sync_count_ = 0;
    int in_sync_count_ = 0;
    SimTimeMs timer_start_ms_ = 0;
};

}  // namespace mobopt::domain