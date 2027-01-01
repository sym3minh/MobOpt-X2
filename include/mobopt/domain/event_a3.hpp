#pragma once

#include "mobopt/domain/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace mobopt::domain {

struct NeighborMeasurement {
    CellId cell_id = kInvalidCellId;
    double rsrp_dbm = kMinPowerDbm;
    double cio_db = 0.0;  // Cell Individual Offset (Ocn) for serving -> neighbor
};

struct A3Trigger {
    CellId target_cell_id = kInvalidCellId;
    double target_rsrp_dbm = kMinPowerDbm;
    double serving_rsrp_dbm = kMinPowerDbm;
    double margin_db = 0.0;
    SimTimeMs trigger_time_ms = 0;
};

// Pure 3GPP TS 36.331 Event A3 entering/leaving predicates
[[nodiscard]] bool is_a3_entering(double serving_rsrp_dbm,
                                  double neighbor_rsrp_dbm,
                                  double ocn_db,
                                  const A3Params& params) noexcept;

[[nodiscard]] bool is_a3_leaving(double serving_rsrp_dbm,
                                 double neighbor_rsrp_dbm,
                                 double ocn_db,
                                 const A3Params& params) noexcept;

// Fixed-capacity Event A3 + TTT detector per UE (zero heap allocation)
class EventA3Detector {
public:
    EventA3Detector() noexcept = default;
    explicit EventA3Detector(A3Params params) noexcept;

    // Evaluates neighbor measurements at now_ms; returns the best newly triggered neighbor
    [[nodiscard]] std::optional<A3Trigger> evaluate(SimTimeMs now_ms,
                                                    double serving_rsrp_dbm,
                                                    const NeighborMeasurement* neighbors,
                                                    std::size_t neighbor_count) noexcept;

    void set_params(A3Params params) noexcept;
    [[nodiscard]] const A3Params& params() const noexcept;
    void reset() noexcept;

    [[nodiscard]] std::size_t tracked_count() const noexcept;
    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return kMaxTrackedNeighbors; }

private:
    enum class EntryState : std::uint8_t {
        Idle = 0,
        Pending,
        Triggered,
    };

    struct Entry {
        CellId neighbor_id = kInvalidCellId;
        SimTimeMs enter_time_ms = 0;
        EntryState state = EntryState::Idle;
        bool seen = false;
    };

    [[nodiscard]] Entry* find_entry(CellId neighbor_id) noexcept;
    [[nodiscard]] Entry* allocate_entry(CellId neighbor_id) noexcept;
    void clear_entry(Entry& entry) noexcept;

    A3Params params_{};
    std::array<Entry, kMaxTrackedNeighbors> entries_{};
    std::size_t tracked_count_ = 0;
};

}  // namespace mobopt::domain