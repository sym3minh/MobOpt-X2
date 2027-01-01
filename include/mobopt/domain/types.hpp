#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace mobopt::domain {

using CellId = std::uint32_t;
using UeId = std::uint32_t;
using SimTimeMs = std::int64_t;
using DurationMs = std::int64_t;

inline constexpr CellId kInvalidCellId = std::numeric_limits<CellId>::max();
inline constexpr std::size_t kMaxTrackedNeighbors = 16;
inline constexpr double kMinPowerDbm = -200.0;

struct Position2D {
    double x_m = 0.0;
    double y_m = 0.0;
};

struct CellConfig {
    CellId id = kInvalidCellId;
    Position2D position{};
    double tx_power_dbm = 46.0;
    double carrier_freq_mhz = 2100.0;
};

struct A3Params {
    double hysteresis_db = 2.0;
    double offset_db = 3.0;
    DurationMs ttt_ms = 320;
    double ofn_db = 0.0;
    double ofp_db = 0.0;
    double ocp_db = 0.0;
};

struct RlfParams {
    double q_out_db = -8.0;
    double q_in_db = -6.0;
    int n310 = 20;
    int n311 = 1;
    DurationMs t310_ms = 1000;
    DurationMs t311_ms = 3000;
};

struct HoTimingParams {
    DurationMs ho_prep_delay_ms = 20;
    DurationMs ho_exec_delay_ms = 30;
    DurationMs t_ho_prep_ms = 500;  // 3GPP TS 36.423 TX2RELOCprep guard timer
    DurationMs t304_ms = 500;
    DurationMs t_store_ue_cntxt_ms = 2000;
    DurationMs t_mts_ms = 1500;
};

enum class HoFailureType : std::uint8_t {
    None = 0,
    TooLate,
    TooEarly,
    WrongCell,
    PingPong,
};

[[nodiscard]] double dbm_to_mw(double dbm) noexcept;
[[nodiscard]] double mw_to_dbm(double mw) noexcept;
[[nodiscard]] double db_sum(double a_db, double b_db) noexcept;
[[nodiscard]] std::string_view to_string(HoFailureType type) noexcept;

}  // namespace mobopt::domain