#pragma once

#include "mobopt/domain/types.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace mobopt::domain {

// 3GPP TS 36.331 Layer 3 filter operating in the linear power domain via db_sum
class L3Filter {
public:
    // Default constructor delegates to k = 4 (non-explicit for aggregate initialization)
    L3Filter() noexcept : L3Filter(4) {}
    // filter_coeff_k is clamped to the 3GPP range [0, 19]; k = 0 disables filtering (a = 1)
    explicit L3Filter(int filter_coeff_k) noexcept;

    [[nodiscard]] double update(double measured_rsrp_dbm) noexcept;
    [[nodiscard]] std::optional<double> value() const noexcept;
    void reset() noexcept;

    [[nodiscard]] int filter_coeff_k() const noexcept;
    [[nodiscard]] double alpha() const noexcept;

private:
    int filter_coeff_k_ = 4;
    double alpha_ = 0.5;
    double prev_weight_db_ = 0.0;
    double meas_weight_db_ = 0.0;
    double filtered_dbm_ = 0.0;
    bool bypass_ = false;
    bool initialized_ = false;
};

// Fixed-capacity per-UE bank of L3 filters (zero heap allocation)
class L3FilterBank {
public:
    L3FilterBank() noexcept = default;
    explicit L3FilterBank(int filter_coeff_k) noexcept;

    // Returns std::nullopt if the cell is new and all slots are occupied
    [[nodiscard]] std::optional<double> update(CellId cell_id, double measured_rsrp_dbm) noexcept;
    [[nodiscard]] std::optional<double> get(CellId cell_id) const noexcept;
    bool remove(CellId cell_id) noexcept;
    void reset() noexcept;

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return kMaxTrackedNeighbors; }

private:
    struct Entry {
        CellId cell_id = kInvalidCellId;
        L3Filter filter;
        bool occupied = false;
    };

    int filter_coeff_k_ = 4;
    std::array<Entry, kMaxTrackedNeighbors> entries_{};
    std::size_t size_ = 0;
};

}  // namespace mobopt::domain