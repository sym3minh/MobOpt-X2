#include "mobopt/domain/l3_filter.hpp"

#include <algorithm>
#include <cmath>

namespace mobopt::domain {

L3Filter::L3Filter(int filter_coeff_k) noexcept
    : filter_coeff_k_(std::clamp(filter_coeff_k, 0, 19)) {
    if (filter_coeff_k_ == 0) {
        alpha_ = 1.0;
        bypass_ = true;
        return;
    }

    // Precompute linear-domain weights once in dB so update() only calls db_sum()
    alpha_ = std::pow(0.5, static_cast<double>(filter_coeff_k_) / 4.0);
    prev_weight_db_ = 10.0 * std::log10(1.0 - alpha_);
    meas_weight_db_ = 10.0 * std::log10(alpha_);
    bypass_ = false;
}

double L3Filter::update(double measured_rsrp_dbm) noexcept {
    if (!initialized_ || bypass_) {
        filtered_dbm_ = measured_rsrp_dbm;
        initialized_ = true;
        return filtered_dbm_;
    }

    // F_n = (1 - a) * F_{n-1} + a * M_n in linear power, evaluated in dB via db_sum
    filtered_dbm_ = db_sum(filtered_dbm_ + prev_weight_db_, measured_rsrp_dbm + meas_weight_db_);
    return filtered_dbm_;
}

std::optional<double> L3Filter::value() const noexcept {
    if (!initialized_) {
        return std::nullopt;
    }
    return filtered_dbm_;
}

void L3Filter::reset() noexcept {
    filtered_dbm_ = 0.0;
    initialized_ = false;
}

int L3Filter::filter_coeff_k() const noexcept { return filter_coeff_k_; }

double L3Filter::alpha() const noexcept { return alpha_; }

L3FilterBank::L3FilterBank(int filter_coeff_k) noexcept
    : filter_coeff_k_(std::clamp(filter_coeff_k, 0, 19)) {}

std::optional<double> L3FilterBank::update(CellId cell_id, double measured_rsrp_dbm) noexcept {
    if (cell_id == kInvalidCellId) {
        return std::nullopt;
    }

    // Single pass: locate existing entry or record the first free slot
    Entry* free_slot = nullptr;
    for (Entry& entry : entries_) {
        if (entry.occupied && entry.cell_id == cell_id) {
            return entry.filter.update(measured_rsrp_dbm);
        }
        if (!entry.occupied && free_slot == nullptr) {
            free_slot = &entry;
        }
    }

    if (free_slot == nullptr) {
        return std::nullopt;
    }

    free_slot->cell_id = cell_id;
    free_slot->filter = L3Filter(filter_coeff_k_);
    free_slot->occupied = true;
    ++size_;
    return free_slot->filter.update(measured_rsrp_dbm);
}

std::optional<double> L3FilterBank::get(CellId cell_id) const noexcept {
    if (cell_id == kInvalidCellId) {
        return std::nullopt;
    }

    for (const Entry& entry : entries_) {
        if (entry.occupied && entry.cell_id == cell_id) {
            return entry.filter.value();
        }
    }
    return std::nullopt;
}

bool L3FilterBank::remove(CellId cell_id) noexcept {
    if (cell_id == kInvalidCellId) {
        return false;
    }

    for (Entry& entry : entries_) {
        if (entry.occupied && entry.cell_id == cell_id) {
            entry.cell_id = kInvalidCellId;
            entry.filter.reset();
            entry.occupied = false;
            --size_;
            return true;
        }
    }
    return false;
}

void L3FilterBank::reset() noexcept {
    for (Entry& entry : entries_) {
        entry.cell_id = kInvalidCellId;
        entry.filter.reset();
        entry.occupied = false;
    }
    size_ = 0;
}

std::size_t L3FilterBank::size() const noexcept { return size_; }

}  // namespace mobopt::domain